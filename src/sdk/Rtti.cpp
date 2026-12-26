#include <array>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include <Windows.h>

#include "core/Memory.hpp"

#include "Rtti.hpp"

namespace nierfw::sdk::rtti {
namespace {
// x64 MSVC RTTI structures (all pointers are image-relative RVAs).
struct CompleteObjectLocator {
    uint32_t signature; // 1 on x64
    uint32_t offset;
    uint32_t cd_offset;
    int32_t type_descriptor;
    int32_t class_descriptor;
    int32_t self;
};

struct ClassHierarchyDescriptor {
    uint32_t signature;
    uint32_t attributes;
    uint32_t num_base_classes;
    int32_t base_class_array;
};

constexpr size_t TYPE_DESCRIPTOR_NAME_OFFSET = 0x10; // after pVFTable + spare
constexpr size_t MAX_NAME = 512;
constexpr uint32_t MAX_BASES = 64;

std::mutex g_cache_mutex{};
std::unordered_map<uintptr_t, std::shared_ptr<const ClassInfo>> g_cache{};

std::optional<std::string> read_decorated_name(uintptr_t type_descriptor) {
    auto name = mem::safe_string<char>(type_descriptor + TYPE_DESCRIPTOR_NAME_OFFSET, MAX_NAME);
    return name && name->starts_with(".?A") ? name : std::nullopt;
}

std::shared_ptr<const ClassInfo> build(uintptr_t vtable) {
    const auto col_ptr = mem::safe_read<uintptr_t>(vtable - sizeof(void*));
    if (!col_ptr) {
        return nullptr;
    }

    const auto col = mem::safe_read<CompleteObjectLocator>(*col_ptr);
    if (!col || col->signature != 1) {
        return nullptr;
    }

    const auto image_base = *col_ptr - static_cast<uintptr_t>(col->self);
    const auto decorated = read_decorated_name(image_base + col->type_descriptor);
    if (!decorated) {
        return nullptr;
    }

    auto info = std::make_shared<ClassInfo>();
    info->decorated = *decorated;
    info->name = undecorate(*decorated);

    if (const auto chd = mem::safe_read<ClassHierarchyDescriptor>(image_base + col->class_descriptor);
        chd && chd->num_base_classes <= MAX_BASES) {
        for (uint32_t i = 0; i < chd->num_base_classes; ++i) {
            const auto bcd_rva = mem::safe_read<int32_t>(image_base + chd->base_class_array + i * sizeof(int32_t));
            if (!bcd_rva) {
                break;
            }
            // BaseClassDescriptor starts with the TypeDescriptor RVA.
            const auto td_rva = mem::safe_read<int32_t>(image_base + *bcd_rva);
            if (!td_rva) {
                break;
            }
            if (const auto base_name = read_decorated_name(image_base + *td_rva); base_name) {
                info->bases.push_back(undecorate(*base_name));
            }
        }
    }

    if (info->bases.empty()) {
        info->bases.push_back(info->name);
    }

    return info;
}

// Copy of a module's non-executable sections, indexed by RVA (the rest is zero).
struct DataImage {
    struct Range {
        size_t begin, end;
    };
    std::vector<uint8_t> bytes;
    std::vector<Range> sections;

    template <typename T> std::optional<T> at(uint64_t rva) const {
        if (rva > bytes.size() || bytes.size() - rva < sizeof(T)) {
            return std::nullopt;
        }
        T value{};
        std::memcpy(&value, bytes.data() + rva, sizeof(T));
        return value;
    }
};

DataImage copy_data(uintptr_t module) {
    DataImage image{};
    const auto dos = mem::safe_read<IMAGE_DOS_HEADER>(module);
    const auto nt = dos && dos->e_magic == IMAGE_DOS_SIGNATURE ? mem::safe_read<IMAGE_NT_HEADERS64>(module + dos->e_lfanew) : std::nullopt;
    if (!nt || nt->Signature != IMAGE_NT_SIGNATURE) {
        return image;
    }
    image.bytes.resize(nt->OptionalHeader.SizeOfImage);
    const auto first = module + dos->e_lfanew + offsetof(IMAGE_NT_HEADERS64, OptionalHeader) + nt->FileHeader.SizeOfOptionalHeader;
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const auto s = mem::safe_read<IMAGE_SECTION_HEADER>(first + i * sizeof(IMAGE_SECTION_HEADER));
        if (!s || (s->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 || s->VirtualAddress >= image.bytes.size()) {
            continue;
        }
        const size_t begin = s->VirtualAddress;
        const size_t size = std::min<size_t>(s->Misc.VirtualSize, image.bytes.size() - begin);
        if (size != 0 && mem::safe_copy(image.bytes.data() + begin, reinterpret_cast<const void*>(module + begin), size)) {
            image.sections.push_back({begin, begin + size});
        }
    }
    return image;
}

// RVA of the first pointer-sized slot whose value (an address) satisfies `match`.
template <typename F> std::optional<size_t> find_slot(const DataImage& image, F&& match) {
    for (const auto& s : image.sections) {
        for (size_t rva = (s.begin + 7) & ~size_t{7}; rva + sizeof(uintptr_t) <= s.end; rva += sizeof(uintptr_t)) {
            if (match(*image.at<uintptr_t>(rva))) {
                return rva;
            }
        }
    }
    return std::nullopt;
}
} // namespace

std::optional<uintptr_t> find_vtable(uintptr_t module, std::string_view class_name) {
    for (const std::string_view prefix : {"class ", "struct "}) {
        if (class_name.starts_with(prefix)) {
            class_name.remove_prefix(prefix.size());
        }
    }
    const auto image = copy_data(module);
    // A vtable follows a pointer to its CompleteObjectLocator, which holds its own RVA and the class's TypeDescriptor.
    const auto slot = find_slot(image, [&](uintptr_t value) {
        const auto col_rva = value - module; // wraps to a huge number below the module: at() rejects it
        const auto col = image.at<CompleteObjectLocator>(col_rva);
        if (!col || col->signature != 1 || static_cast<uint32_t>(col->self) != col_rva) {
            return false;
        }
        const size_t name = static_cast<uint32_t>(col->type_descriptor) + TYPE_DESCRIPTOR_NAME_OFFSET;
        if (name >= image.bytes.size()) {
            return false;
        }
        const auto text = reinterpret_cast<const char*>(image.bytes.data() + name);
        const std::string_view decorated{text, strnlen(text, std::min(MAX_NAME, image.bytes.size() - name))};
        return decorated.starts_with(".?A") && (decorated == class_name || undecorate(decorated) == class_name);
    });
    return slot ? std::optional{module + *slot + sizeof(uintptr_t)} : std::nullopt;
}

std::optional<uintptr_t> find_global_object(uintptr_t module, std::string_view class_name) {
    const auto vtable = find_vtable(module, class_name);
    if (!vtable) {
        return std::nullopt;
    }
    const auto slot = find_slot(copy_data(module), [&](uintptr_t value) { return value == *vtable; });
    return slot ? std::optional{module + *slot} : std::nullopt;
}

std::string undecorate(std::string_view d) {
    // .?AV (class) / .?AU (struct) + Name@Scope1@Scope2@@
    if (d.size() < 6 || !(d.starts_with(".?AV") || d.starts_with(".?AU")) || !d.ends_with("@@") || d.find("?$") != std::string_view::npos) {
        return std::string{d};
    }

    auto body = d.substr(4, d.size() - 6);
    std::vector<std::string_view> parts{};
    while (!body.empty()) {
        const auto at = body.find('@');
        parts.push_back(body.substr(0, at));
        if (at == std::string_view::npos) {
            break;
        }
        body.remove_prefix(at + 1);
    }

    std::string out{};
    for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        if (!out.empty()) {
            out += "::";
        }
        out += *it;
    }
    return out;
}

std::shared_ptr<const ClassInfo> from_vtable(uintptr_t vtable) {
    if (vtable == 0) {
        return nullptr;
    }

    {
        std::scoped_lock _{g_cache_mutex};
        if (const auto it = g_cache.find(vtable); it != g_cache.end()) {
            return it->second;
        }
    }

    auto info = build(vtable);

    std::scoped_lock _{g_cache_mutex};
    // Negative results are cached too, but bounded: garbage "vtables" from stale objects must not
    // grow the cache forever.
    if (info != nullptr || g_cache.size() < 4096) {
        g_cache.emplace(vtable, info);
    }
    return info;
}

std::shared_ptr<const ClassInfo> from_object(uintptr_t object) {
    const auto vtable = mem::safe_read<uintptr_t>(object);
    return vtable ? from_vtable(*vtable) : nullptr;
}

bool derives_from(const ClassInfo& info, std::string_view class_name) {
    for (const auto& b : info.bases) {
        if (b == class_name) {
            return true;
        }
    }
    return false;
}
} // namespace nierfw::sdk::rtti
