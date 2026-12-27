#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>
#include <system_error>
#include <variant>

#include <spdlog/spdlog.h>

#include "YorhaMods.hpp"

namespace nierfw::core::yorha_mods {
namespace {
// A root value: a string, an array of strings, or anything else (kept only to report a wrong type).
struct Other {};
using Value = std::variant<std::string, std::vector<std::string>, Other>;

struct Document {
    std::vector<std::pair<std::string, Value>> keys; // root keys, in file order
    bool has_table{};                                // a [table] or [[array]] header follows the root keys
    bool mixed_array{};                              // an array held something other than strings
};

// Just enough TOML for mod.toml and disabled_mods.toml.
class Parser {
public:
    explicit Parser(std::string_view text) : m_text{text} {}

    std::optional<Document> parse() {
        Document doc{};
        while (true) {
            skip_blank(true);
            if (eof()) {
                return doc;
            }
            if (peek() == '[') { // only the root table matters here
                doc.has_table = true;
                return doc;
            }
            std::string key{};
            if (!parse_key(key)) {
                return std::nullopt;
            }
            skip_blank(false);
            if (eof() || peek() != '=') {
                return std::nullopt;
            }
            ++m_pos;
            skip_blank(false);
            Value value{};
            if (!parse_value(value, doc)) {
                return std::nullopt;
            }
            skip_blank(false);
            if (!eof() && peek() != '\n' && peek() != '\r') {
                return std::nullopt; // two values on one line
            }
            doc.keys.emplace_back(std::move(key), std::move(value));
        }
    }

private:
    bool eof() const { return m_pos >= m_text.size(); }
    char peek() const { return m_text[m_pos]; }

    // Spaces and comments; also line breaks when `lines`.
    void skip_blank(bool lines) {
        while (!eof()) {
            const char c = peek();
            if (c == ' ' || c == '\t' || (lines && (c == '\n' || c == '\r'))) {
                ++m_pos;
            } else if (c == '#') {
                while (!eof() && peek() != '\n') {
                    ++m_pos;
                }
            } else if (m_pos == 0 && m_text.substr(0, 3) == "\xEF\xBB\xBF") {
                m_pos = 3; // UTF-8 BOM
            } else {
                return;
            }
        }
    }

    static bool is_bare(char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    }

    bool parse_key(std::string& out) {
        if (!eof() && (peek() == '"' || peek() == '\'')) {
            return parse_string(out);
        }
        const auto start = m_pos;
        while (!eof() && (is_bare(peek()) || peek() == '.')) {
            ++m_pos;
        }
        out.assign(m_text.substr(start, m_pos - start));
        return !out.empty();
    }

    bool parse_string(std::string& out) {
        const char quote = peek();
        const bool multi = m_text.substr(m_pos, 3) == std::string(3, quote);
        m_pos += multi ? 3 : 1;
        if (multi && !eof() && peek() == '\n') {
            ++m_pos; // a newline right after the opening quotes is dropped
        }
        while (!eof()) {
            const char c = peek();
            if (multi ? m_text.substr(m_pos, 3) == std::string(3, quote) : c == quote) {
                m_pos += multi ? 3 : 1;
                return true;
            }
            if (!multi && (c == '\n' || c == '\r')) {
                return false;
            }
            if (c == '\\' && quote == '"') {
                if (m_pos + 1 >= m_text.size()) {
                    return false;
                }
                const char e = m_text[m_pos + 1];
                m_pos += 2;
                switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                default: out += '\\'; out += e; break; // \u.... kept as written: ids and paths are ASCII
                }
                continue;
            }
            out += c;
            ++m_pos;
        }
        return false;
    }

    // A value that is not a string or an array: up to the end of the line, a ',' or a ']' (for arrays).
    void skip_other(bool in_array) {
        while (!eof()) {
            const char c = peek();
            if (c == '\n' || c == '\r' || c == '#' || (in_array && (c == ',' || c == ']'))) {
                return;
            }
            ++m_pos;
        }
    }

    bool parse_value(Value& out, Document& doc) {
        if (eof()) {
            return false;
        }
        if (peek() == '"' || peek() == '\'') {
            std::string s{};
            if (!parse_string(s)) {
                return false;
            }
            out = std::move(s);
            return true;
        }
        if (peek() == '[') {
            ++m_pos;
            std::vector<std::string> items{};
            bool mixed = false;
            while (true) {
                skip_blank(true);
                if (eof()) {
                    return false;
                }
                if (peek() == ']') {
                    ++m_pos;
                    break;
                }
                if (peek() == '"' || peek() == '\'') {
                    std::string s{};
                    if (!parse_string(s)) {
                        return false;
                    }
                    items.push_back(std::move(s));
                } else if (peek() == '[' || peek() == '{') {
                    return false; // nested arrays / inline tables: not used by these files
                } else {
                    mixed = true;
                    skip_other(true);
                }
                skip_blank(true);
                if (!eof() && peek() == ',') {
                    ++m_pos;
                }
            }
            if (mixed) {
                doc.mixed_array = true;
                out = Other{};
            } else {
                out = std::move(items);
            }
            return true;
        }
        if (peek() == '{' || peek() == '=' || peek() == '\n' || peek() == '\r' || peek() == '#') {
            return false; // inline table (not used here) or no value at all
        }
        skip_other(false);
        out = Other{};
        return true;
    }

    std::string_view m_text;
    size_t m_pos{};
};

// The launcher's trim: whitespace at both ends.
std::string trimmed(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) {
        return {};
    }
    const auto last = s.find_last_not_of(" \t\r\n");
    return std::string{s.substr(first, last - first + 1)};
}

std::string normalized_path(std::string_view rel) {
    std::string out = trimmed(rel);
    std::replace(out.begin(), out.end(), '\\', '/');
    const auto first = out.find_first_not_of('/');
    if (first == std::string::npos) {
        return {};
    }
    const auto last = out.find_last_not_of('/');
    return out.substr(first, last - first + 1);
}

// Windows paths: compare without case.
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; });
    return s;
}

std::optional<std::string> read_file(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    std::ostringstream ss{};
    ss << in.rdbuf();
    return ss.str();
}

std::string utf8(const std::filesystem::path& p) {
    const auto u8 = p.u8string();
    return std::string{u8.begin(), u8.end()};
}

constexpr std::array<std::string_view, 8> k_text_keys{
    "id", "display_name", "author", "issues_url", "support_url", "version", "nams_min_version", "plugin"};
constexpr std::array<std::string_view, 3> k_list_keys{"requires_plugins", "requires", "replaces"};
} // namespace

std::optional<Manifest> parse_manifest(std::string_view text) {
    auto doc = Parser{text}.parse();
    if (!doc) {
        return std::nullopt;
    }

    Manifest m{};
    for (const auto& [key, value] : doc->keys) {
        const bool text_key = std::find(k_text_keys.begin(), k_text_keys.end(), key) != k_text_keys.end();
        const bool list_key = std::find(k_list_keys.begin(), k_list_keys.end(), key) != k_list_keys.end();
        if (!text_key && !list_key) {
            if (m.problem.empty()) {
                m.problem = "unknown key '" + key + "'";
            }
            continue;
        }
        if ((text_key && !std::holds_alternative<std::string>(value)) ||
            (list_key && !std::holds_alternative<std::vector<std::string>>(value))) {
            if (m.problem.empty()) {
                m.problem = "'" + key + "' has the wrong type";
            }
            continue;
        }
        if (text_key) {
            const auto v = trimmed(std::get<std::string>(value));
            if (key == "id") {
                m.id = v;
            } else if (key == "display_name") {
                m.display_name = v;
            } else if (key == "version") {
                m.version = v;
            } else if (key == "author") {
                m.author = v;
            }
        } else if (key == "requires") {
            for (const auto& item : std::get<std::vector<std::string>>(value)) {
                if (auto v = trimmed(item); !v.empty()) {
                    m.required.push_back(std::move(v));
                }
            }
        }
    }
    if (m.problem.empty() && doc->has_table) {
        m.problem = "a [table] is not allowed (all keys go at the top of the file)";
    }
    if (m.problem.empty() && m.id.empty()) {
        m.problem = "no id";
    }
    return m;
}

std::vector<std::string> parse_disabled(std::string_view text) {
    std::vector<std::string> out{};
    const auto doc = Parser{text}.parse();
    if (!doc) {
        return out;
    }
    for (const auto& [key, value] : doc->keys) {
        if (key == "disabled" && std::holds_alternative<std::vector<std::string>>(value)) {
            for (const auto& item : std::get<std::vector<std::string>>(value)) {
                if (auto v = normalized_path(item); !v.empty()) {
                    out.push_back(std::move(v));
                }
            }
        }
    }
    return out;
}

std::string nams_id(std::string_view raw) {
    std::string id{};
    id.reserve(raw.size());
    for (const char c : raw) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') {
            id += c;
        } else if (c >= 'A' && c <= 'Z') {
            id += static_cast<char>(c - 'A' + 'a');
        } else {
            id += '_';
        }
    }
    return id;
}

bool is_disabled(const std::vector<std::string>& entries, std::string_view rel_path) {
    const auto rel = lower(normalized_path(rel_path));
    for (const auto& entry : entries) {
        const auto e = lower(entry);
        if (rel == e || (rel.size() > e.size() && rel.compare(0, e.size(), e) == 0 && rel[e.size()] == '/')) {
            return true;
        }
    }
    return false;
}

std::vector<Mod> scan(const std::filesystem::path& nams_dir) {
    std::vector<Mod> mods{};
    std::error_code ec{};
    const auto mods_dir = nams_dir / L"mods";
    if (!std::filesystem::is_directory(mods_dir, ec)) {
        return mods;
    }

    std::vector<std::string> disabled{};
    if (const auto text = read_file(nams_dir / L"disabled_mods.toml")) {
        disabled = parse_disabled(*text);
    }

    for (const auto& entry : std::filesystem::directory_iterator{mods_dir, ec}) {
        if (!entry.is_directory(ec)) {
            continue;
        }
        const auto folder = utf8(entry.path().filename());
        if (folder.empty() || folder[0] == '.' || folder[0] == '_') {
            continue; // the launcher ignores these too
        }
        const auto text = read_file(entry.path() / L"mod.toml");
        if (!text) {
            continue; // not a mod with a manifest (data-only mods may have none)
        }
        auto manifest = parse_manifest(*text);
        if (!manifest) {
            // Only worth a warning when it looks like one of ours.
            if (text->find(k_framework_id) != std::string::npos) {
                spdlog::warn("[YoRHa mods] {}: mod.toml is not valid TOML, mod skipped", folder);
            }
            continue;
        }
        const bool ours = std::any_of(manifest->required.begin(), manifest->required.end(),
            [](const std::string& id) { return nams_id(id) == k_framework_id; });
        if (!ours || nams_id(manifest->id) == k_framework_id) {
            continue; // other loaders' mods, and the framework itself
        }
        if (!manifest->problem.empty()) {
            spdlog::warn("[YoRHa mods] {}: mod.toml: {}; YoRHa Protocol skips such a mod, so it is not loaded", folder, manifest->problem);
            continue;
        }

        Mod mod{folder, std::move(*manifest), entry.path()};
        mod.disabled = is_disabled(disabled, "mods/" + folder);
        mods.push_back(std::move(mod));
    }

    std::sort(mods.begin(), mods.end(), [](const Mod& a, const Mod& b) { return lower(a.folder) < lower(b.folder); });
    return mods;
}
} // namespace nierfw::core::yorha_mods
