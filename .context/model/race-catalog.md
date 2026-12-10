# Race catalog

The official catalog contains 84 race articles under `core/sheet/resources/race-library/races/`. The Wiki displays the introduction, racial traits, alternate racial traits and favored-class options. The catalog also stores heritages and supplementary information for future use. See [dataset coverage and editorial status](race-source-coverage.md) before updating entries. Adaro registers its ability adjustments, aquatic classification, languages, senses, movement, natural armor and bite. Rain Frenzy starts inactive. The player toggles it according to weather and depth. Breathing, poison handling and shark telepathy have reminders.

Saves resolve race and choice IDs against the active catalog on load. A save using a removed race needs a compatible definition to open. Advancing a character requires choosing a race. Test-only definitions under `core/sheet/tests/fixtures/race-catalog/` exercise these mechanics independently.

The [previous coverage report](../history/2026-11-13-race-catalog.md) records the former 63 entries and their manual portions.

The Aasimar Sorcerer gains +1 caster level per four selections on Sorcerer casts with the GOOD descriptor. The preview and cast result include it.

The Aasimar Paladin uses one six-selection interval for the allied save bonuses of Aura of Courage, Resolve and Righteousness. Each acquired aura displays its own morale bonus, starting at +4. Allies apply it to the indicated saves within 3 m.

The Aasimar Oracle invests in learned revelations. Each six selections for the same revelation increase only its effective Oracle level by one. Removing the revelation suspends those selections; relearning it restores them. Selections saved for the old unspecified reminder need manual reassignment.

The Aasimar Cleric adds one point per two selections to a shared Channel Energy damage bonus for positive energy against undead or Alignment Channel damage to evil outsiders. The Classes panel displays the bonus for manual channel rolls.

The Aasimar Cavalier adds one point to Challenge melee damage per four selections. Its daily uses follow real Cavalier level.

Each Aasimar Bard performance option awards its own feature one effective level per six selections. The Bard’s toggle applies its competence attack and weapon damage bonuses and conditional morale save bonus on the performing sheet. The grouped picker lists all 13 base Bard performances by name, each with its own six-selection count. The Classes panel shows the effective level on each acquired performance. Historical selections of the unspecified manual option need reassignment.

Android registers the Android subtype under Humanoid and counts as Construct for type-dependent effects. It grants its physical and sensory traits, six immunity entries and conditional saving throw bonuses. Repairing Nanites replaces the immediate action for Nanite Surge. Its healing trigger, the single-roll bonus and daily use require manual resolution. Emotionless excludes morale bonuses across the sheet through the source-owned bonusTypeExclusion effect.

Aphorite has ten baseline traits, four selectable alternatives and eleven favored-class rewards. Share Knowledge retains electricity resistance and the poison save bonus. Planar Envoy replaces the starting language choice and Skilled. Eternal Smith and Urban Memories each replace Protection from Chaos. Crystalline Dust starts inactive and grants its maintenance action while enabled. The miss roll, daily rounds and crafting progress are manual. Favored rewards track fractional selections, with reminders where a class feature or another character receives the benefit. The Wizard casting grant supplies caster level from Wizard levels. Every three Aphorite Wizard selections add one caster level to lawful spells. Known spells that create glyphs, runes or symbols are matched by spell ID when they lack that descriptor. Other qualifying spells have a reminder.
