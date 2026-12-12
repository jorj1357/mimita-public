-- @bind world
-- Slice-1 proof probe: read, audited grant, negative grants, durable save,
-- then load the accepted file back and read it again.
local p = mimita.profile.get(1)
if p then
  mimita.log.info("profile gold=" .. tostring(p.gold) .. " xp=" .. tostring(p.xp) .. " rev=" .. tostring(p.revision))
  local ok = mimita.profile.grant(1, 10, 5, "slice1-proof", 1)
  local bad1 = mimita.profile.grant(1, -1, 0, "", 0)
  local bad2 = mimita.profile.grant(1, 10, 0, "slice1-proof", 0)
  local saveOp = mimita.profile.save(1)
  mimita.log.info("profile grant=" .. tostring(ok) .. " bad1=" .. tostring(bad1) .. " bad2=" .. tostring(bad2) .. " saveOp=" .. tostring(saveOp))
  wait(3)
  local loadOp = mimita.profile.load(1)
  mimita.log.info("profile loadOp=" .. tostring(loadOp))
  wait(3)
  local q = mimita.profile.get(1)
  if q then
    mimita.log.info("profile after load gold=" .. tostring(q.gold) .. " xp=" .. tostring(q.xp) .. " rev=" .. tostring(q.revision))
  end
end
