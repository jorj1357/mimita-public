-- @bind world
-- @capabilities interaction.add, interaction.on_activate, log.warn, project.file_read, project.file_write, ui.announce
-- Guided proof navigation only. This script never performs or auto-passes an editor goal.

local PROGRESS_PREFIX = "animation_proof_goal_"
local GOALS = {
    { "GUI sign", "Use the in-game GUI tools to make a sign. Save, reopen, and verify it." },
    { "Place a rig", "Place a rig, select it in the viewport or Explorer, and inspect its parts." },
    { "Custom body model", "Put a rig with a custom body model here. Verify the rig parts stay editable." },
    { "60-tick walk", "Key ticks 0, 15, 30, 45, 60. Scrub each pose, play the walk, save, and reopen." },
    { "Weapon on a limb", "Attach a sword to a limb. Scrub the sword animation and verify the attachment." },
    { "Weapon transform", "Animate weapon position, rotation/orientation, and scale. Compare multiple ticks." },
    { "Weapon model and color", "Change weapon model and color during the clip. Save, reopen, and inspect." },
    { "Actor playback", "Bind the clip to an actor and verify it plays for the intended actor state." },
    { "Independent hitbox", "Separate the weapon hit volume from its model and verify it while scrubbing." },
    { "Fighter moveset", "Author an original Captain Falcon-inspired moveset: poses, active windows, movement, and hit volumes." },
    { "Sound and custom movement", "Verify tick-timed positioned sounds. Build an arbitrary-part actor and a separate Luau movement mode." },
}

local current = 1
local confirmed = {}

local function report(event, extra)
    local state = extra or ""
    mimita.log.warn(string.format("anim.proof.goal.%s goal=%d goal_count=%d state=%s", event, current, #GOALS, state))
end

local function read_progress()
    for i = 1, #GOALS do
        local value = mimita.project.file_read(PROGRESS_PREFIX .. tostring(i) .. ".txt")
        confirmed[i] = value == "confirmed"
    end
end

local function announce_goal(event)
    local goal = GOALS[current]
    local mark = confirmed[current] and "CONFIRMED BY CREATOR" or "NOT CONFIRMED"
    mimita.ui.announce(string.format("Animation Proof Lab | %02d/%02d %s | %s | %s", current, #GOALS, goal[1], mark, goal[2]), 12.0)
    report(event, mark)
end

local function save_current(value)
    local text = value and "confirmed" or "unconfirmed"
    local ok, err = mimita.project.file_write(PROGRESS_PREFIX .. tostring(current) .. ".txt", text)
    if ok then
        confirmed[current] = value
        report(value and "confirmed" or "cleared", "write_ok")
    else
        mimita.log.warn(string.format("anim.proof.progress.write_failed goal=%d reason=%s", current, tostring(err)))
    end
    announce_goal("viewed")
end

mimita.interaction.add({ position = { x = -2.0, y = -8.0, z = 0.9 }, radius = 1.25, tag = "animation_proof_previous", label = "Animation Proof Lab: Previous goal" })
mimita.interaction.add({ position = { x = 0.0, y = -8.0, z = 0.9 }, radius = 1.25, tag = "animation_proof_confirm", label = "Animation Proof Lab: Confirm goal" })
mimita.interaction.add({ position = { x = 2.0, y = -8.0, z = 0.9 }, radius = 1.25, tag = "animation_proof_next", label = "Animation Proof Lab: Next goal" })
mimita.interaction.add({ position = { x = 0.0, y = -5.5, z = 0.9 }, radius = 1.25, tag = "animation_proof_clear", label = "Animation Proof Lab: Clear goal confirmation" })

read_progress()
announce_goal("viewed")

mimita.interaction.on_activate(function(info)
    local tag = info.tag
    if tag == "animation_proof_previous" then
        current = (current - 2) % #GOALS + 1
        announce_goal("navigation")
    elseif tag == "animation_proof_next" then
        current = current % #GOALS + 1
        announce_goal("navigation")
    elseif tag == "animation_proof_confirm" then
        save_current(true)
    elseif tag == "animation_proof_clear" then
        save_current(false)
    end
end)
