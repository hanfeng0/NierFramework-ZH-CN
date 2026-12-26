-- Smoke test: quest / weapon constants and nier.quest without a game (everything unavailable, nothing crashes).
nier.log("SMOKETEST quest ids =", nier.quest.JEAN_PAULS_MELANCHOLY, nier.quest.EMILS_DETERMINATION, "weapon ids =",
    nier.weapon.VIRTUOUS_CONTRACT, nier.weapon.EMIL_HEADS, "names =", nier.enums.name("weapon", 1070), nier.enums.name("quest", 130))
nier.log("SMOKETEST quest unavailable =", nier.quest.get(nier.quest.AMNESIA), #nier.quest.list(), "bad args rejected =",
    not pcall(nier.quest.get, 70), not pcall(nier.quest.get, nil), not pcall(nier.quest.is_complete, nier.quest.AMNESIA))
