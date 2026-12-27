-- 自由飞行（Free Flight，NierFramework 模组）。
-- 默认按键：F9 = 开关飞行（玩家 + 搭档）。飞行中：W/A/S/D 相对相机移动，空格 = 上升，
-- Ctrl = 下降，Alt = 加速。
-- 手柄（XInput；PlayStation 手柄经 Steam Input）：L3 + R3（同时按下双摇杆）= 开关飞行，左摇杆 =
-- 移动（模拟量），RT = 上升，LT = 下降，按住 L3 = 加速。
-- 所有按键都可以在菜单（Insert）> 脚本 > 自由飞行 里修改：点一下某个动作的按键或手柄键，
-- 再按下新按键或新手柄键（组合键 = 同时按住再松开）。Esc 取消。
-- 保存在 nierframework/free_flight.cfg。
local SPEED, BOOST = 18.0, 2.5
local WING_BACK, WING_SIDE, WING_UP, WING_EASE = 7.0, 4.0, 1.5, 2.5 -- metres, metres, metres, 1/s

if not (nier.keys and nier.gamepad) then
    error("自由飞行需要更新版本的 NierFramework（nier.keys / nier.gamepad）：请更新 dinput8.dll")
end
local K, PAD = nier.keys, nier.gamepad

-- Actions in UI order: default key and pad buttons (a list = combo, held together; no pad = `stick`, the left stick
-- direction that does it).
local ACTIONS = {
    { id = "toggle", label = "开关飞行", key = "F9", pad = { "L3", "R3" } },
    { id = "forward", label = "前进", key = "W", stick = "up" },
    { id = "back", label = "后退", key = "S", stick = "down" },
    { id = "left", label = "向左", key = "A", stick = "left" },
    { id = "right", label = "向右", key = "D", stick = "right" },
    { id = "up", label = "上升", key = "SPACE", pad = { "RT" } },
    { id = "down", label = "下降", key = "CTRL", pad = { "LT" } },
    { id = "boost", label = "加速（按住）", key = "ALT", pad = { "L3" } },
}

-- Saved settings: key names ("F9") and pad combos ("ls+rs" = button names joined by "+").
local function default_pad(a)
    if not a.pad then return nil end
    local names = {}
    for _, alias in ipairs(a.pad) do names[#names + 1] = PAD[alias] end
    return table.concat(names, "+")
end
local settings = { pad = {} }
local function reset_settings()
    for _, a in ipairs(ACTIONS) do
        settings[a.id] = a.key
        settings.pad[a.id] = default_pad(a)
    end
end
reset_settings()
nier.config.load("free_flight", settings)

-- Key of an action. Older .cfg files saved numbers ("120"): still understood.
local function key_of(id)
    local v = settings[id]
    return K[v] or tonumber(v)
end
local function key_label(id)
    local vk = key_of(id)
    return vk and (K.name(vk) or ("按键 " .. vk)) or "无"
end
local function combo_of(id)
    local s = settings.pad[id]
    if not s or s == "" then return nil end
    local t = {}
    for name in s:gmatch("[^+]+") do t[#t + 1] = name end
    return t
end
local function pad_label_of(id)
    local combo = combo_of(id)
    if not combo then return "无" end
    local t = {}
    for i, name in ipairs(combo) do t[i] = PAD.name(name) end
    return table.concat(t, " + ")
end

local toggle, flying, last_t, landing = false, false, nil, nil
local pos = nil -- our own position while flying: the game's plane movement (W = up...) is overwritten every tick
local landing_until = 0
local binding = nil                       -- action waiting for a new key (UI)
local pad_binding, pad_capture = nil, nil -- action waiting for pad button(s), buttons pressed so far
local use_pad = false                     -- this tick: a controller is there and the framework menu is closed
local toggle_was = false

-- Held this tick: its key, or its pad combo. Nothing while the framework menu is open (the game sees no input then).
local function down(id)
    if nier.is_menu_open() then return false end
    local vk = key_of(id)
    if vk and nier.input.key_down(vk) then return true end
    local combo = use_pad and combo_of(id)
    return combo and PAD.down(combo) or false
end

-- Key binding: the next key pressed (window message) becomes the action's key.
nier.on_input(function(msg, key)
    if msg ~= nier.input.msg.KEY_DOWN and msg ~= nier.input.msg.SYS_KEY_DOWN then return end
    if pad_binding and key == K.ESC then
        pad_binding, pad_capture = nil, nil
        return
    end
    if not binding then return end
    if key ~= K.ESC and key ~= K.INSERT then -- Esc cancels; Insert opens the framework menu
        settings[binding] = K.name(key) or tostring(key)
        nier.config.save("free_flight", settings)
        nier.log("FLY key", binding, "=", key_label(binding))
    end
    binding = nil
end)

-- Pad binding: every button pressed while capturing joins the combo; done once all are released.
nier.on_frame(function()
    if not pad_binding then return end
    local p = PAD.get() -- read even with the menu open: the binding happens there
    if not p then return end
    local any = false
    for _, name in ipairs(PAD.buttons()) do
        if p.buttons[name] then
            any = true
            pad_capture = pad_capture or {}
            if not pad_capture[name] then
                pad_capture[name] = true
                pad_capture[#pad_capture + 1] = name
            end
        end
    end
    if not any and pad_capture and #pad_capture > 0 then
        settings.pad[pad_binding] = table.concat(pad_capture, "+")
        nier.config.save("free_flight", settings)
        nier.log("FLY pad", pad_binding, "=", pad_label_of(pad_binding))
        pad_binding, pad_capture = nil, nil
    end
end)

nier.on_draw_ui(function()
    if not imgui.collapsing_header("自由飞行") then return end
    imgui.text(flying and "飞行中" or "未飞行")
    local gp = PAD.get()
    imgui.text(gp and ("手柄 " .. gp.index .. " 已连接") or "未检测到手柄（XInput）")
    for _, a in ipairs(ACTIONS) do
        local label = binding == a.id and "请按键……（Esc 取消）" or key_label(a.id)
        if imgui.button(label .. "##" .. a.id) then binding, pad_binding = a.id, nil end
        imgui.same_line()
        local pl = not a.pad and ("左摇杆 " .. ({ up = "上", down = "下", left = "左", right = "右" })[a.stick]) or pad_binding == a.id and "请按手柄按键……（Esc 取消）"
            or pad_label_of(a.id)
        if imgui.button(pl .. "##pad_" .. a.id) and a.pad then pad_binding, pad_capture, binding = a.id, nil, nil end
        imgui.same_line()
        imgui.text(a.label)
    end
    if imgui.button("重置按键") then
        reset_settings()
        nier.config.save("free_flight", settings)
        binding, pad_binding, pad_capture = nil, nil, nil
    end
end)

local function take_off(p)
    local ok = p:set_flying(true)
    if not ok then nier.log("FLY get on failed") return end
    local partner = nier.player.partner()
    if partner then
        local pok, err = pcall(p.call, p, "Pl0000.setBuddyFlightUnit")
        nier.log("FLY partner on (setBuddyFlightUnit)", pok and "ok" or err)
    end
    nier.player.block_movement(true)
    flying, last_t = true, nil
    local x, y, z = p:get_position()
    pos = x and {x, y, z} or nil
    nier.log("FLY on")
end

local function land(p)
    nier.player.block_movement(false)
    p:set_flying(false)
    flying = false
    landing = nier.time() + 0.3 -- take the partner off its ship (retried) and put it next to the player
    landing_until = nier.time() + 4
    nier.log("FLY off")
end

nier.on_update(function()
    local p = nier.get_player_entity()
    if not p then return end
    local pad = not pad_binding and PAD.get() or nil
    use_pad = pad ~= nil
    local toggle_now = binding == nil and down("toggle")
    if toggle_now and not toggle_was then toggle = true end -- on the press, not every tick it is held
    toggle_was = toggle_now
    if toggle then
        toggle = false
        if flying then land(p) else take_off(p) end
    end
    if landing and nier.time() >= landing then
        local partner = nier.player.partner()
        local ship = partner and partner:get_flight_unit()
        if partner and ship then
            local ok = partner:set_flying(false)
            nier.log(string.format("FLY partner %X still on ship %X: set_flying(false) -> %s", partner.handle, ship.handle, tostring(ok)))
            landing = nier.time() + 0.3
            if nier.time() > landing_until then landing = nil nier.log("FLY partner: gave up") end
        else
            landing = nil
            if partner then
                local x, y, z = p:get_position()
                partner:set_position(x + 2, y, z + 2)
                partner:set_action(0)
                nier.log(string.format("FLY partner %X placed next to the player", partner.handle))
            else
                nier.log("FLY no partner found when landing")
            end
        end
    end
    if not flying then return end
    if not p:get_flight_unit() then land(p) return end -- the game took the ship away

    local now = nier.time()
    local dt = last_t and math.min(now - last_t, 0.1) or 0
    last_t = now
    if nier.game.is_paused() then return end

    local cam = nier.camera.get()
    if not cam then return end
    local fx, fz = cam.target.x - cam.position.x, cam.target.z - cam.position.z
    local len = math.sqrt(fx * fx + fz * fz)
    if len < 1e-4 then return end
    fx, fz = fx / len, fz / len
    local rx, rz = -fz, fx

    local mx, my, mz = 0, 0, 0
    if down("forward") then mx, mz = mx + fx, mz + fz end
    if down("back") then mx, mz = mx - fx, mz - fz end
    if down("right") then mx, mz = mx + rx, mz + rz end
    if down("left") then mx, mz = mx - rx, mz - rz end
    if pad and not nier.is_menu_open() then -- left stick: analog, camera-relative like W/A/S/D (y up = forward)
        local sx, sy = pad.left.x, pad.left.y
        mx, mz = mx + fx * sy + rx * sx, mz + fz * sy + rz * sx
    end
    local hlen = math.sqrt(mx * mx + mz * mz)
    if hlen > 1 then mx, mz = mx / hlen, mz / hlen end -- keys + stick together: no faster than one of them
    if down("up") then my = my + 1 end
    if down("down") then my = my - 1 end
    if my > 1 then my = 1 elseif my < -1 then my = -1 end
    local step = SPEED * (down("boost") and BOOST or 1) * dt
    if not pos then local x0, y0, z0 = p:get_position() pos = {x0, y0, z0} end
    pos[1], pos[2], pos[3] = pos[1] + mx * step, pos[2] + my * step, pos[3] + mz * step
    local x, y, z = pos[1], pos[2], pos[3]
    p:set_position(x, y, z) -- every tick: only our keys move the ship

    -- partner: eased toward a wing spot instead of glued to the player
    local partner = nier.player.partner()
    if partner and partner:get_flight_unit() then
        local tx, ty, tz = x - fx * WING_BACK + rx * WING_SIDE, y + WING_UP, z - fz * WING_BACK + rz * WING_SIDE
        local px, py, pz = partner:get_position()
        if px then
            local k = math.min(WING_EASE * dt, 1)
            local d2 = (tx - px) ^ 2 + (ty - py) ^ 2 + (tz - pz) ^ 2
            if d2 > 60 * 60 then k = 1 end -- far away (teleport, loading): snap
            partner:set_position(px + (tx - px) * k, py + (ty - py) * k, pz + (tz - pz) * k)
        end
    end
end)
