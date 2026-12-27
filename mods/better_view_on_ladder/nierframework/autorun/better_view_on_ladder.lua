-- better_view_on_ladder.lua（爬楼梯更好的视角 1.0）：2B 或 A2 爬梯子时，镜头对准她的臀部。
--
-- 梯子 = 玩家动作 59（A2 实测：sub 0 从下进入，3 悬挂，4 上下爬，5/6/7/8 从顶部进入，5/6/10 从顶部离开；
-- 跳下会切到动作 6/11）。sub 10（顶部最后一步离开）会释放镜头。
-- 镜头以固定俯仰角跟随臀部骨骼（0x000）（游戏在下爬时会抬高自己的镜头，所以固定在游戏角度上加只会跟着变），
-- 上爬和下爬各有一套预设（方向 = 臀部的垂直速度），爬梯结束时平滑过渡回游戏相机。
--
-- 参数在「脚本」页签里调；「保存」写入 nierframework/better_view_on_ladder.cfg。
-- 需要带 nier.camera.set_offset 表形式（pitch, yaw）的 NierFramework。
local LADDER_ACTION = 59
local RELEASE_SUB = 10 -- last step off at the top
local HIPS_BONE = 0x000
local DIRECTION_SPEED = 0.15 -- m/s of vertical hips speed that counts as climbing up / going down

local settings = {
    enabled = true,
    affect_2b = true,
    affect_a2 = true,
    blend_time = 0.022, -- s to move ~63% of the way in / out (how fast the camera moves in and back out)
    -- angle: degrees, negative = below the hips looking up; rotate: degrees around her (positive = to the right),
    -- added to the game's direction
    up = { distance = 0.724, height = -0.043, angle = -80.0, rotate = 0.0 },
    down = { distance = 0.756, height = -0.113, angle = -65.798, rotate = -63.858 },
}
local function copy(t)
    local c = {}
    for k, v in pairs(t) do
        c[k] = type(v) == "table" and copy(v) or v
    end
    return c
end
local DEFAULTS = copy(settings)
nier.config.load("better_view_on_ladder", settings)

local AFFECTED = { ["2B"] = "affect_2b", ["A2"] = "affect_a2" }
local PRESET_KEYS = { "distance", "height", "angle", "rotate" }

local weight = 0.0   -- 0 = game camera, 1 = full ladder view
local focus = nil    -- current smoothed focus point {x, y, z}
local current = { distance = settings.up.distance, height = settings.up.height, angle = settings.up.angle, rotate = settings.up.rotate }
local direction = "up"
local last_hips_y, vy = nil, 0.0
local last_time = nil
local game_angle = nil
local status = "空闲"

local function on_ladder()
    local p = nier.get_player()
    if not p then
        return false
    end
    local key = AFFECTED[p.character]
    if not key or not settings[key] then
        return false
    end
    return p.action_state == LADDER_ACTION and p.action_substate ~= RELEASE_SUB
end

local function hips()
    local e = nier.get_player_entity()
    if not e then
        return nil
    end
    local x, y, z = e:get_bone_position(HIPS_BONE)
    if not x then
        return nil
    end
    return { x, y, z }
end

local function lerp(a, b, t)
    return a + (b - a) * t
end

-- The game's camera this frame (before our rewrite): look-at point and vertical angle in degrees.
local function game_camera()
    local c = nier.camera.get()
    if not c then
        return nil, nil
    end
    local dx, dy, dz = c.position.x - c.target.x, c.position.y - c.target.y, c.position.z - c.target.z
    local h = math.sqrt(dx * dx + dz * dz)
    local angle = h > 1e-4 and math.deg(math.atan(dy, h)) or nil
    return { c.target.x, c.target.y, c.target.z }, angle
end

local function release()
    nier.camera.clear_focus()
    nier.camera.clear_offset()
    weight, focus, last_hips_y = 0.0, nil, nil
end

nier.on_frame(function()
    local now = nier.time()
    local dt = last_time and math.min(now - last_time, 0.1) or 0.0
    last_time = now

    local active = settings.enabled and on_ladder()
    local goal_point = active and hips() or nil
    if active and not goal_point then
        active = false
    end

    if not active and weight <= 0.0 then
        status = "空闲"
        return
    end

    -- smoothing factor for this frame (exponential, frame-rate independent)
    local k = settings.blend_time > 0.0 and (1.0 - math.exp(-dt / settings.blend_time)) or 1.0
    weight = lerp(weight, active and 1.0 or 0.0, k)

    local game_point
    game_point, game_angle = game_camera()

    if active then
        -- direction from the hips' vertical speed; hanging still keeps the last direction
        if last_hips_y and dt > 0.0 then
            vy = lerp(vy, (goal_point[2] - last_hips_y) / dt, math.min(dt * 8.0, 1.0))
            if vy > DIRECTION_SPEED then
                direction = "up"
            elseif vy < -DIRECTION_SPEED then
                direction = "down"
            end
        end
        last_hips_y = goal_point[2]
    else
        goal_point = game_point
        if weight < 0.02 or not goal_point then
            release()
            status = "空闲"
            return
        end
    end

    local preset = settings[direction]
    for _, key in ipairs(PRESET_KEYS) do
        current[key] = lerp(current[key], preset[key], k)
    end

    if not focus then
        focus = game_point or goal_point
    end
    for i = 1, 3 do
        focus[i] = lerp(focus[i], goal_point[i], k)
    end

    -- fixed angle: add whatever turns the game's angle into ours (blended by weight)
    local pitch = game_angle and (current.angle - game_angle) * weight or 0.0

    nier.camera.set_focus(focus[1], focus[2], focus[3])
    nier.camera.set_offset({
        distance = lerp(1.0, current.distance, weight),
        height = lerp(0.0, current.height, weight),
        pitch = pitch,
        yaw = current.rotate * weight,
    })
    status = active and ("爬梯中，方向：" .. (direction == "up" and "向上" or "向下")) or "回归中"
end)

local function preset_ui(name, preset)
    imgui.text(name)
    local _, v
    _, v = imgui.slider_float("距离##" .. name, preset.distance, 0.2, 1.5)
    preset.distance = v
    _, v = imgui.slider_float("高度##" .. name, preset.height, -1.0, 1.0)
    preset.height = v
    _, v = imgui.slider_float("角度（度）##" .. name, preset.angle, -80.0, 80.0)
    preset.angle = v
    _, v = imgui.slider_float("旋转（度）##" .. name, preset.rotate, -180.0, 180.0)
    preset.rotate = v
end

nier.on_draw_ui(function()
    if not imgui.collapsing_header("爬楼梯更好的视角") then
        return
    end
    imgui.text("状态：" .. status .. "  （相机：" .. nier.camera.status() .. "）")
    imgui.text(string.format("游戏相机角度：%s", game_angle and string.format("%.1f 度", game_angle) or "?"))
    _, settings.enabled = imgui.checkbox("启用", settings.enabled)
    _, settings.affect_2b = imgui.checkbox("2B", settings.affect_2b)
    imgui.same_line()
    _, settings.affect_a2 = imgui.checkbox("A2", settings.affect_a2)
    local _, v = imgui.slider_float("过渡时间（秒）", settings.blend_time, 0.0, 2.0)
    settings.blend_time = v
    imgui.separator()
    preset_ui("向上攀爬", settings.up)
    imgui.separator()
    preset_ui("向下攀爬", settings.down)
    imgui.separator()
    if imgui.button("保存") then
        nier.config.save("better_view_on_ladder", settings)
    end
    imgui.same_line()
    if imgui.button("恢复默认") then
        settings = copy(DEFAULTS)
    end
    if not settings.enabled and weight > 0.0 then
        release()
    end
end)
