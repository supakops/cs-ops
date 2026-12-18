# Streak badges

- `source_30_days.webp`: the 30 badges (one per day of the daily challenge streak), drawn by the project owner.
- `cut.py`: cuts them out of the sheet upscaled 4x (Lanczos + sharpening), transparent background, 384x288 PNGs `hd/day_N.png`.
- `fix.py`: corrections (emerald stars of days 10-12, ruby star of day 16, stray shadow lines).
- `clean.py`: removes the shadow strokes of the sheet under the badges.
- `fx.py`: light sweep sheets `shine_N.png` (days 7-30, 24 frames of 192x144, 6 per row); `glow.png` (256) and `rays_0/1.png` (512) come from cairo.
- `gen.py`: `badge_sparkle.png` (and the first, unused set of 8 badges).

The PNGs go to `game/cstrike/gfx/csops/badges/` (the menu draws them, see mainui `menus/MainDash.h`).
