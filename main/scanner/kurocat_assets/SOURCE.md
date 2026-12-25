KuroCat artwork and layout adapted from S7venYoung/zmk-prospector,
branch codex/kblade-scanner-twelve-themes, commit
84230f4c29fbe5cd9b26deba216657459a0dd54c (MIT).
Weather window behavior and refreshed font subset follow
ae3b1aebe62cf80ceb8ac88def54ca800b76eb1e. Brighter cream-room sky and separated
day/night window palettes follow ec3565a2ca74c3a4c72a70175135d07328067dde.
Provider data is Open-Meteo,
CC BY 4.0. Weather frames retain observation age and expire after one hour.

Upstream character attribution: qianyiai/KuroCat, KuroCat Contributors.
See LICENSE. Noto Sans SC subset fonts retain their OFL-1.1 attribution and
NotoSansSC-OFL.txt. Frame data and fonts are copied without modification.

Cube uses a native 240x240 layout with horizontally fitted room coordinates,
full-height placement, enlarged 147x125 characters and wider quota cards.
Indexed frames are resized in place before
scanline decoding. Only the selected palette is instantiated. WPM drives
idle/working animation. Existing Codex remaining percentages and five-hour
absolute reset clock feed the two cards. CODEX4 also carries the official weekly
reset epoch and its Mac timezone offset; the weekly card shows month/day and time.
Unknown resets stay unknown; no reset date is inferred from remaining quota.
