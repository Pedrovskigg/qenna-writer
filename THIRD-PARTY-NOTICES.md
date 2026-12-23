# Third-Party Notices

Qenna Writer (this repository) is licensed under the **Qenna Writer License**
— GPLv3 as a base, with a Commons Clause condition, an attribution
requirement and the other conditions stated at the top of the license. See [LICENSE](LICENSE) for the binding text. It also uses the third-party
components listed below, each under its own license. Full license texts are
in the [`licenses/`](licenses/) folder except where noted.

## Qt 6.8.3

Modules used: Core, Gui, Widgets, Svg, Multimedia, Network, TextToSpeech.

- **License:** GNU Lesser General Public License v3.0 (LGPL-3.0) — official
  open-source Qt build.
- **Usage:** Unmodified, dynamically linked. The Qt `.dll` files ship
  alongside `qenna-writer.exe` in the installed folder and can be replaced
  by the user with a compatible Qt build, as required by the LGPL.
- **Source:** https://www.qt.io/download-open-source /
  https://code.qt.io/cgit/qt/qt5.git
- **Full text:** [`licenses/LGPL-3.0.txt`](licenses/LGPL-3.0.txt)

## FFmpeg (via Qt Multimedia's FFmpeg backend)

Bundled as `avcodec-61.dll`, `avformat-61.dll`, `avutil-59.dll`,
`swresample-5.dll`, `swscale-8.dll` — Qt Multimedia's official FFmpeg-based
media backend, distributed unmodified as shared libraries by the Qt project.

- **License:** GNU Lesser General Public License v2.1 or later (LGPL-2.1+).
- **Usage:** Unmodified, dynamically linked.
- **Source:** https://ffmpeg.org / https://github.com/FFmpeg/FFmpeg
- **Full text:** see [`licenses/hunspell/COPYING-LGPL-2.1.txt`](licenses/hunspell/COPYING-LGPL-2.1.txt)
  (same license text; Hunspell's copy is reused here to avoid duplicating
  the file twice in this repo).

## Hunspell v1.7.2

Spell-checking engine, compiled from source in `third_party/hunspell/` (not
committed to this repo — see [cmake/Hunspell.cmake](cmake/Hunspell.cmake) for
how to fetch it) and statically linked into `qenna-writer.exe`.

- **License:** Triple-licensed by upstream under GPL-2.0, LGPL-2.1, or
  MPL-1.1 (your choice). Qenna Writer relies on the **LGPL-2.1** option.
- **Usage:** Unmodified.
- **Source:** https://github.com/hunspell/hunspell
- **Full texts:** [`licenses/hunspell/`](licenses/hunspell/) (all three
  upstream options included, as shipped by the Hunspell project itself).

## libmypaint 1.6.1 (Board sketch brushes)

The brush engine of MyPaint, used by the Board's Sketch sheet.

- **License:** ISC — Copyright (C) 2008-2011 Martin Renold and contributors.
- **Usage:** Compiled statically from `third_party/libmypaint` (the official
  1.6.1 sources). Changes for Qenna: a CMake build without GLib or gettext,
  and the json-c brush loader left out (`QENNA_NO_JSONC`); the app reads
  `.myb` files with Qt instead. See `third_party/libmypaint/README-QENNA.md`.
- **Source:** https://github.com/mypaint/libmypaint
- **Full text:** [`third_party/libmypaint/COPYING`](third_party/libmypaint/COPYING)

## MyPaint brushes (Board sketch brushes)

The seven built-in Sketch brushes (`resources/brushes/*.myb`) are settings from
the official mypaint-brushes package, by David Revoy (deevad) and the MyPaint
"classic" set.

- **License:** CC0 1.0 Universal (public domain dedication), per the
  package's `Licenses.dep5`.
- **Source:** https://github.com/mypaint/mypaint-brushes
- **Details:** [`resources/brushes/README.md`](resources/brushes/README.md)

## Spell-checking dictionaries (pt_BR, en_US, es_ES)

Hunspell dictionaries bundled under `src/assets/spell/<locale>/` (shipped
alongside `qenna-writer.exe` as `spell/<locale>/`), used by the Hunspell
engine above. Each locale carries its own upstream `license` file inside
its folder.

- **pt_BR** — LibreOffice "VERO" Brazilian Portuguese dictionary, by
  Raimundo Moura. Dual-licensed LGPL-3.0+ or MPL-1.1+. Qenna Writer relies
  on the **LGPL-3.0** option. Full text: [`licenses/LGPL-3.0.txt`](licenses/LGPL-3.0.txt).
  Source: https://pt-br.libreoffice.org/projetos/projeto-vero-verificador-ortografico/
- **en_US** — SCOWL-derived English dictionary, by Kevin Atkinson.
  Permissive custom license (free use, copy, modification, and
  distribution with copyright notice retained) — see
  [`src/assets/spell/en_US/license`](src/assets/spell/en_US/license) for
  the exact terms. Source: http://wordlist.sourceforge.net
- **es_ES** — LibreOffice Spanish (Spain) dictionary, originally by
  Santiago Bosio. Triple-licensed GPL-3.0+, LGPL-3.0+, or MPL-1.1+. Qenna
  Writer relies on the **LGPL-3.0** option. Full text:
  [`licenses/LGPL-3.0.txt`](licenses/LGPL-3.0.txt). Source:
  https://github.com/LibreOffice/dictionaries (`es/` folder).

## Spell-checking dictionaries downloaded on demand (it_IT, fr_FR)

Not bundled. Downloaded only when a project's spell-checking language follows
an app language whose dictionary is not shipped with the installer, and
stored unmodified in the user's application data folder (`spell/<locale>/`).
Fetched from https://github.com/LibreOffice/dictionaries.

- **it_IT** — Italian Writing Aids extension, © LibreItalia – Marina Latini
  and earlier authors. **GNU GPL 3.0.** Source: `it_IT/` folder (license and
  credits in `README_it_IT.txt`).
- **fr_FR** — "Dictionnaires orthographiques français" v7.7, by Olivier R.
  (Grammalecte) and contributors. **Mozilla Public License 2.0.** Source:
  `fr_FR/dictionaries/` folder (credits in `README_dict_fr.txt`).

## MinGW-w64 runtime

Bundled as `libgcc_s_seh-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll` —
required by any executable built with the MinGW-w64 GCC toolchain.

- **`libgcc_s_seh-1.dll` / `libstdc++-6.dll`:** GNU General Public License
  v3.0, with the **GCC Runtime Library Exception 3.1** (which permits
  linking without extending GPL terms to the linking program). Same GPL-3.0
  text as this project's own [LICENSE](LICENSE); exception text at
  https://www.gnu.org/licenses/gcc-exception-3.1.html.
- **`libwinpthread-1.dll`:** MIT-style license.
  Full text: [`licenses/MIT.txt`](licenses/MIT.txt)
- **Source:** https://www.mingw-w64.org

## OpenWordnet-PT (thesaurus data, Brazilian Portuguese)

Bundled as `src/assets/thesaurus/th_pt_BR.dat`, installed alongside the
executable. This file is a **derivative work**: the synsets, glosses and
part-of-speech data from OpenWordnet-PT were converted from the original
RDF/Turtle distribution into the flat lookup format the application reads.
No lexical content was added or altered.

- **License:** Creative Commons Attribution 4.0 International (CC BY 4.0).
- **Attribution:** OpenWordnet-PT — Valeria de Paiva, Alexandre Rademaker,
  Gerard de Melo, and contributors.
- **Source:** https://github.com/own-pt/openWordnet-PT
- **Full text:** https://creativecommons.org/licenses/by/4.0/

## MyThes thesaurus data (English, Spanish, Italian, French)

Not bundled. Downloaded on demand — when the app starts in one of these
languages, or when the user asks for synonyms in it — and stored in the
user's application data folder. Fetched from the LibreOffice dictionaries
repository.

- **`th_en_US_v2.dat`:** derived from Princeton WordNet — see the WordNet
  license at https://wordnet.princeton.edu/license-and-commercial-use
  (copy in the source repository as `en/WordNet_license.txt`).
- **`th_es_v2.dat`:** OpenThesaurus – Tesauro Español, by Marcelo Garrone.
  **GNU LGPL 2.1.** Credits in `es/README_th_es.txt`; full text in
  [`licenses/hunspell/COPYING-LGPL-2.1.txt`](licenses/hunspell/COPYING-LGPL-2.1.txt)
  (same license text).
- **`th_it_IT_v2.dat`:** Dizionario dei sinonimi italiano, © Daniela Volta,
  Giovanni Zuliani, Davide Prina, Andrea Pescetti, LibreItalia – Marina
  Latini. **GNU GPL 3.0.** Credits in `it_IT/README_th_it_IT.txt`.
- **`thes_fr.dat`:** Dictionnaire des synonymes français myThes v2.3, by
  Frédéric Labbé (Dicollecte/Grammalecte). **GNU LGPL 2.1 or later.** Credits
  in `fr_FR/dictionaries/README_thes_fr.txt`; full text in
  [`licenses/hunspell/COPYING-LGPL-2.1.txt`](licenses/hunspell/COPYING-LGPL-2.1.txt).
- **MyThes format/engine reference license:** BSD 3-Clause,
  Copyright 2003 Kevin B. Hendricks.
- **Source:** https://github.com/LibreOffice/dictionaries

## World map data (Pensário map)

Bundled under `src/assets/geo/` and `src/assets/flags/`, used offline by the
world map. Converted to the formats the app reads; no geographic content was
added.

- **Natural Earth** — country and state borders (`countries.geojson`,
  `states.geojson`). **Public domain.** Made with Natural Earth.
  Source: https://www.naturalearthdata.com
- **GeoNames** — cities (`cities.tsv`) and country facts
  (`countries_info.tsv`). **Creative Commons Attribution 4.0 (CC BY 4.0).**
  Attribution: GeoNames (https://www.geonames.org).
  Full text: https://creativecommons.org/licenses/by/4.0/
- **GEBCO elevation image (NASA Visible Earth)** — source of the shaded relief
  (`relief.png`) and of the coastline used to synthesize the ocean depth
  texture (`ocean.png`). Image by NASA Earth Observatory, from the GEBCO
  bathymetry/topography data. Source:
  https://visibleearth.nasa.gov/images/73934
- **Natural Earth II raster** — land cover (forest, desert, ice) baked, with
  the app's own planet painter, into the globe textures (`earth.jpg`,
  `earth8k/`, `clouds.jpg`, `lights.png`). **Public domain.** Made with
  Natural Earth. Source: https://www.naturalearthdata.com
- **flag-icons** — country flags (`src/assets/flags/*.svg`).
  **MIT License**, Copyright (c) 2013 Panayiotis Lipiridis.
  Source: https://github.com/lipis/flag-icons
  Full text: [`licenses/MIT.txt`](licenses/MIT.txt)

## Bundled fonts

Qenna Writer bundles ~120 open-source font families under
`src/assets/fonts/`, each in its own SIL Open Font License 1.1 (OFL) folder
with the original `OFL.txt`/license file and copyright notices intact, as
required by the OFL. See each font's own folder for its specific copyright
holder(s).

- **License:** SIL Open Font License 1.1.
- **Source:** https://openfontlicense.org

## Character silhouettes (photos from Unsplash)

The 38 bust silhouettes in `src/assets/silhouettes/` (offered when a character
has no photo) were traced from photos published on Unsplash: each one is the
subject's outline, cut out and reduced to flat tones by a script, not the photo
itself.

- **License:** Unsplash License (free to use, modify and distribute,
  commercially or not; attribution not required but given here).
- **Source:** https://unsplash.com/license
  - `m01.png`: photo by Cesar Rincon, https://unsplash.com/photos/XHVpWcr5grQ
  - `m02.png`: photo by Christian Buehner, https://unsplash.com/photos/DItYlc26zVI
  - `m03.png`: photo by Emmanuel Yeboah Okine, https://unsplash.com/photos/DzAFv1iVMGg
  - `m04.png`: photo by Ian Dooley, https://unsplash.com/photos/d1UPkiFd04A
  - `m05.png`: photo by Jurica Koletic, https://unsplash.com/photos/7YVZYZeITc8
  - `m06.png`: photo by LinkedIn Sales Solutions, https://unsplash.com/photos/pAtA8xe_iVM
  - `m07.png`: photo by Ludovic Migneault, https://unsplash.com/photos/4uj3iZ5m084
  - `m08.png`: photo by Mason Wilkes, https://unsplash.com/photos/TMgQMXoglsM
  - `m09.png`: photo by Taylor, https://unsplash.com/photos/8Vt2haq8NSQ
  - `m10.png`: photo by Bjorn Pierre, https://unsplash.com/photos/PcW-mKVF3oY
  - `m11.png`: photo by Brooke Cagle, https://unsplash.com/photos/Nm70URdtf3c
  - `m12.png`: photo by Dima Dallacqua, https://unsplash.com/photos/4c23dXiYPhc
  - `m13.png`: photo by Gift Habeshaw, https://unsplash.com/photos/ImFZSnfobKk
  - `m14.png`: photo by Hà Nguyễn, https://unsplash.com/photos/OFSQ6bHjFjs
  - `m15.png`: photo by JJ Jordan, https://unsplash.com/photos/JBqwqLG0SXw
  - `m16.png`: photo by Laurence Cruz, https://unsplash.com/photos/P7yvmajPvkM
  - `m17.png`: photo by Mubariz Mehdizadeh, https://unsplash.com/photos/Py8F6-hRn5o
  - `m18.png`: photo by Salome Guruli, https://unsplash.com/photos/6GgCyNnF6Zs
  - `m19.png`: photo by Gift Habeshaw, https://unsplash.com/photos/kMDGYvqSess
  - `f01.png`: photo by Aiony Haust, https://unsplash.com/photos/3TLl_97HNJo
  - `f02.png`: photo by Andrey Zvyagintsev, https://unsplash.com/photos/x0c6vTO5ibA
  - `f03.png`: photo by Ayo Ogunseinde, https://unsplash.com/photos/6W4F62sN_yI
  - `f04.png`: photo by Batel Studio, https://unsplash.com/photos/ttSRjiYG_WM
  - `f05.png`: photo by Jake Nackos, https://unsplash.com/photos/IF9TK5Uy-KI
  - `f06.png`: photo by Jessica Felicio, https://unsplash.com/photos/_cvwXhGqG-o
  - `f07.png`: photo by Jimmy Fermin, https://unsplash.com/photos/bqe0J0b26RQ
  - `f08.png`: photo by Olena Bohovyk, https://unsplash.com/photos/XttWKETqCCQ
  - `f09.png`: photo by Rafaella Mendes Diniz, https://unsplash.com/photos/et_78QkMMQs
  - `f10.png`: photo by Yunming Wang, https://unsplash.com/photos/G9f4Enb8XVM
  - `f11.png`: photo by Aiony Haust, https://unsplash.com/photos/j5L0X1ioajw
  - `f12.png`: photo by Amin Rk, https://unsplash.com/photos/LtV1m_mu7yg
  - `f13.png`: photo by Brian Lawson, https://unsplash.com/photos/gfR5vwWe0bw
  - `f14.png`: photo by Denis Pozdeev, https://unsplash.com/photos/BxDKRZpduDY
  - `f15.png`: photo by Eduardo Barrios, https://unsplash.com/photos/XMCLLGGMMYU
  - `f16.png`: photo by Isaiah Mcclean, https://unsplash.com/photos/DrVJk1EaPSc
  - `f17.png`: photo by See Plus, https://unsplash.com/photos/Fd8lBcvbgR0
  - `f18.png`: photo by Dwayne Joe, https://unsplash.com/photos/kRVZWfFsWvg
  - `f19.png`: photo by Lola Azizada, https://unsplash.com/photos/HyoTmwZQwWU

## Theme background photos (2.0)

The background images of these themes are derived from photographs. Some are
used as published and some were recolored.

- **License:** Unsplash License (https://unsplash.com/license)
  - Above the Weather, Aerial Survey: photo by Nicolas Prieto, https://unsplash.com/photos/sMJaf08ugD0
  - Fitz Roy, Last Light: photo by Andrew Svk, https://unsplash.com/photos/150fZ07GQqs
- **License:** Pexels License (https://www.pexels.com/license/)
  - Heat Lightning: photo by Kaan Demircan, https://www.pexels.com/photo/11019539/
  - Bus Window: photo by Darius Krause, https://www.pexels.com/photo/2242461/
  - Last Train: photo by George Zografidis, https://www.pexels.com/photo/13865985/
  - Singing Dunes: photo by Marjan Taghipour, https://www.pexels.com/photo/13620627/
  - Marble Portico: photo by Melih Özmen, https://www.pexels.com/photo/38440456/
  - Frost Feather: photo by Snapwire, https://www.pexels.com/photo/205792/
  - Underpass: photo by stelios ΒΚ, https://www.pexels.com/photo/38973829/
  - Rotunda: photo by Willian Santos, https://www.pexels.com/photo/7443909/
  - Reading Room: photo by Louie Cepeda, https://www.pexels.com/photo/28436227/
- **License:** Pixabay Content License (https://pixabay.com/service/license-summary/)
  - Cloud Sea: photo by yoshitaka2, https://pixabay.com/photos/clouds-7530090/

## Theme background photos (2.1)

The background images of these themes are derived from photographs and
artwork scans published on Unsplash (recolored, filtered or used as they
are). Museum and library scans are public-domain artworks shared on
Unsplash by the institutions named below.

- **License:** Unsplash License (https://unsplash.com/license)
  - Barbizon: photo by The Cleveland Museum of Art, https://unsplash.com/photos/G9fBPl-8vBY
  - Blue Distance, Cross Process, Mauve Ridges: photo by Marek Piwnicki, https://unsplash.com/photos/-_OuVFhN5BU
  - Blue Dune: photo by Daniel Olah, https://unsplash.com/photos/6KQETG8J-zI
  - Full Moon, Light Leak: photo by Thula Na, https://unsplash.com/photos/ddJ9PNYjric
  - Gale Warning, Late Edition, Pewter Squall: photo by Ant Rozetsky, https://unsplash.com/photos/q-DJ9XhKkhA
  - Gilt Frame, Varnish Night: photo by The Cleveland Museum of Art, https://unsplash.com/photos/yzO7Wt6Ppsw
  - Grand Tour, Cocoa Alps: photo by Europeana, https://unsplash.com/photos/MdVURXJRMsU
  - Hand-Tinted, Heather Valley: photo by British Library, https://unsplash.com/photos/gUDNK8NqYHk
  - Hidden City, Sabattier: photo by Arto Marttinen, https://unsplash.com/photos/K2K1Ec_51SA
  - Lith, Ash Rose: photo by Erika, https://unsplash.com/photos/U6GYjO-9jBM
  - Long Exposure: photo by Joseph Barrientos, https://unsplash.com/photos/oQl0eVYd_n8
  - Low Tide, Faded Print: photo by Kace Rodriguez, https://unsplash.com/photos/p3OzJuT_Dks
  - Luminism: photo by Boston Public Library, https://unsplash.com/photos/9p-Rs1YfVMQ
  - Midtown, Path of Neo: photo by Tom Moser, https://unsplash.com/photos/uR6VahqorEk
  - Miniature, Temple Dusk: photo by Filiz Elaerts, https://unsplash.com/photos/C62Tb_iodQE
  - Old Growth, Instant Film, Fog Pine: photo by Pine Watt, https://unsplash.com/photos/2Hzmz15wGik
  - Out of Focus: photo by Bro Takes Photos, https://unsplash.com/photos/V-LB7BLRqBs
  - Red Sky at Night, Low Sun: photo by Sergio Mena Ferreira, https://unsplash.com/photos/N5sC8zZUgy4
  - Rose Summit, Park Poster: photo by Jerry Zhang, https://unsplash.com/photos/ePpaQC2c1xA
  - Sublime: photo by Art Institute of Chicago, https://unsplash.com/photos/a1_FBTLuvU4
  - Ukiyo-e: photo by The Metropolitan Museum of Art, https://unsplash.com/photos/ZBH-w0cjl6E
  - Vacancy, Vacancy Light, Signal Loss: photo by Olga Iacovlenco, https://unsplash.com/photos/uiyrzYXO8n0
  - Windward: photo by Birmingham Museums Trust, https://unsplash.com/photos/yRDu4_w4g4A
  - Zone System: photo by Ashish Kumar Senapati, https://unsplash.com/photos/uqHSe-zZN4A

## Theme background images (2.8)

The background images of these themes are derived from public-domain artwork
scans shared on Unsplash by the museums named below (cropped, mirrored, tiled
or darkened).

- **License:** Unsplash License (https://unsplash.com/license)
  - Fell Road: photo by Birmingham Museums Trust, https://unsplash.com/photos/-IAS_N85adA
  - Hundred Birds: photo by The Cleveland Museum of Art, https://unsplash.com/photos/dmJLRuKfNvU
  - Red Leaves: photo by The Cleveland Museum of Art, https://unsplash.com/photos/tkfq2N57-qw
  - Scholar's Pine (松下高士): photo by The Walters Art Museum, https://unsplash.com/photos/17cN3tYHJrI
  - Shan Shui (山水): photo by The Cleveland Museum of Art, https://unsplash.com/photos/htniLGkTwLM

## Theme background images (museum artwork, December 2026)

The background images of these themes are cropped from scans of public-domain
paintings and prints.

- **Unsplash** (Unsplash License, https://unsplash.com/license), shared by the museums named:
  - Eden: photo by The Cleveland Museum of Art, https://unsplash.com/photos/B_LWxByYaIY
  - Fireship: photo by Europeana, https://unsplash.com/photos/LPYx__bZvn8
  - Golden Age: photo by Europeana, https://unsplash.com/photos/4YoxjlwVOTo
  - Lamplighter: photo by The Metropolitan Museum of Art, https://unsplash.com/photos/qjj4LGre7Yo
  - Larch Valley: photo by The Cleveland Museum of Art, https://unsplash.com/photos/F76U8X8Re3Q
  - Liber Studiorum: photo by The Metropolitan Museum of Art, https://unsplash.com/photos/oseXh7-O0lc
  - Lookout: photo by Europeana, https://unsplash.com/photos/DSbKLQkrZPQ
  - Melee: photo by Birmingham Museums Trust, https://unsplash.com/photos/5EUh-tq31eA
  - Mezzotint: photo by The Metropolitan Museum of Art, https://unsplash.com/photos/UKWO7cA443E
  - Millrace: photo by Europeana, https://unsplash.com/photos/k_4BBKHCGAI
  - Moonwater: photo by Europeana, https://unsplash.com/photos/UDH9_vf6D38
  - Nave: photo by Birmingham Museums Trust, https://unsplash.com/photos/Un97RJl6CNg
  - Pastoral: photo by Boston Public Library, https://unsplash.com/photos/EVXHYqDi6Cc
  - Picturesque: photo by Boston Public Library, https://unsplash.com/photos/4ODjHndnYu0
  - Plein Air: photo by Art Institute of Chicago, https://unsplash.com/photos/Wu3NkCmjbWU
  - Shore Path: photo by Boston Public Library, https://unsplash.com/photos/03VtkLeqMs4
  - Sienna: photo by Europeana, https://unsplash.com/photos/wWNz7wlv8zk
  - Thicket: photo by The Metropolitan Museum of Art, https://unsplash.com/photos/_uvq5PQgVDw
  - Turrets: photo by Europeana, https://unsplash.com/photos/EU3RjL1BEog
  - Willow Bend: photo by The New York Public Library, https://unsplash.com/photos/B7Ky4-dG-VQ
- **Saint-Rémy:** Vincent van Gogh, *The Starry Night* (1889). Public domain; scan by the
  Google Art Project via Wikimedia Commons,
  https://commons.wikimedia.org/wiki/File:Van_Gogh_-_Starry_Night_-_Google_Art_Project.jpg
- **Wilderness:** Frederic Edwin Church, *Twilight in the Wilderness* (1860).
  The Cleveland Museum of Art, Mr. and Mrs. William H. Marlatt Fund, 1965.233. CC0 (Open Access),
  https://www.clevelandart.org/art/1965.233
- **Cloud Study:** John Constable, *Cloud Study: Stormy Sunset* (1821-1822).
  National Gallery of Art, Washington, 1998.20.1. CC0 (Open Access),
  https://www.nga.gov/artworks/104243-cloud-study-stormy-sunset

## Theme background photos (space and city, December 2026)

Photos from Unsplash (Unsplash License, https://unsplash.com/license). Poimandres Tower and
Kanagawa Dragon Lights are recoloured with a gradient map; Silver Lining is mirrored.

- Carina: photo by NASA, https://unsplash.com/photos/-hI5dX2ObAs
- Cosmic Cliffs: photo by Mori M, https://unsplash.com/photos/Vvd6huHtHBE
- Dust Lane: photo by NASA Hubble Space Telescope, https://unsplash.com/photos/pP8l1DIApkc
- Kanagawa Dragon Lights: photo by Zero Take, https://unsplash.com/photos/YcYUC4e-sbk
- Milkomeda: photo by NASA Hubble Space Telescope, https://unsplash.com/photos/SkInLcVMCUI
- Narrowband: photo by Arnaud Girault, https://unsplash.com/photos/Sbdljjw3WBI
- Overtime: photo by Polina Kuzovkova, https://unsplash.com/photos/zd8v_Ig3ndg
- Pillars: photo by NASA Hubble Space Telescope, https://unsplash.com/photos/F2Nw-52w9Ek
- Poimandres Tower: photo by Ethan Lin, https://unsplash.com/photos/AEKdzZn_bBI
- Sampa: photo by R Spegel, https://unsplash.com/photos/QcJ8CjQEVAE
- Silver Lining: photo by Jack Taylor, https://unsplash.com/photos/oe8sIOWI9xY
- Steam World: photo by NASA Hubble Space Telescope, https://unsplash.com/photos/Omo3yQkasdk
- Victoria Peak: photo by Wong Manho, https://unsplash.com/photos/G-wmyDLUcCg
- White Dwarf: photo by NASA Hubble Space Telescope, https://unsplash.com/photos/nZF0xFE0Z8o

## Theme background photos (Tony Silva)

The background image of these themes is a photograph by Tony Silva, sent
directly to the author and used with permission (upscaled and color
adjusted). It is not under an open license.

  - Violet Hour, Fog Hour: photo by Tony Silva
