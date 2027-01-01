# Tunes

Tracker tunes for the music player ([src/mod.h](../src/mod.h)) to play and be tested with.

## Not ours: four chiptunes by CityXen

Four short chiptunes in ProTracker's `.mod` format (4 channels), by **CityXen (CXN)**, from
[github.com/cityxen/mods](https://github.com/cityxen/mods), where they are named `mod.<name>.mod`. That
repository has no licence file. Its README gives the terms, in CityXen's words (read 1 Jan 2027):

> You may use these MODS freely, but please credit CityXen (CXN). Thank you!

So: they are not under this project's licences, they stay CityXen's, and anything that plays or shares them
credits CityXen (CXN).

| File | Tune | Made | The original on YouTube |
|---|---|---|---|
| [aardvark_anomaly.mod](aardvark_anomaly.mod) | Aardvark Anomaly | Oct 2020 | [video](https://www.youtube.com/watch?v=vxDqcMxuQ9U) |
| [covid19-sux.mod](covid19-sux.mod) | COVID-19 Sux! | May 2020 | [video](https://www.youtube.com/watch?v=X55E1keT9B4) |
| [deadline_returns.mod](deadline_returns.mod) | Deadline Returns | May 2020 | [video](https://www.youtube.com/watch?v=RpaHbNb-iII) |
| [helmetguy3.mod](helmetguy3.mod) | Helmet Guy | May 2020 | [video](https://www.youtube.com/watch?v=gC1oql2FqrU) |

To see what is inside one, read by our own code: build the PC tests ([tests.md](../tests.md)), then
`build-tests/bin/mod_show tunes/helmetguy3.mod 0` (the number is a pattern to print, row by row).
