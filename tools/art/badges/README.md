# Streak badges

- `source_30_days.webp`: the 30 badges (one per day of the daily challenge streak), drawn by the project owner.
- `cut.py`: cuts them out of the sheet (transparent background, 192x144 PNGs `day_N.png`).
- `fix.py`: corrections (emerald stars of days 10-12, ruby star of day 16, stray shadow lines).
- `fx.py`: animation images: light sweep sheets `shine_N.png` (days 7-30), `glow.png`, `rays_0/1.png`.
- `gen.py`: `badge_sparkle.png` (and the first, unused set of 8 badges).

The PNGs go to `game/cstrike/gfx/csops/badges/` (the menu draws them, see mainui `menus/MainDash.h`).
