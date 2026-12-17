# Third-party code in OpenDash

| Code | From | Licence | Full text |
|---|---|---|---|
| `game/` (parts) | Open-GD, https://github.com/Open-GD/OpenGD | GPL-3.0 | `LICENSE` |
| `engine/`, `game/CMakeLists.txt` and `game/proj.*/` (parts) | axmol, https://github.com/axmolengine/axmol | MIT | upstream repository at `engine/AXMOL_COMMIT` |
| `engine/overlay/3rdparty/glfw/` | GLFW, https://github.com/glfw/glfw | zlib, Copyright (c) 2014 Jonas Ådahl | header of each file |
| `engine/overlay/3rdparty/yasio/` | yasio, https://github.com/yasio/yasio | MIT, Copyright (c) 2012-2025 HALX99 | header of each file |
| `engine/overlay/extensions/physics-nodes/` | axmol, https://github.com/axmolengine/axmol | zlib, Copyright (c) 2019 Erin Catto, Copyright (c) 2021 Peter Eismann | header of each file |
| `engine/overlay/extensions/DragonBones/` | DragonBones, https://github.com/DragonBones/DragonBonesCPP | MIT, Copyright (c) 2012-2018 DragonBones team and other contributors | header of `CCArmatureDisplay.h` |
| `engine/overlay/extensions/spine/` | Spine Runtimes, https://github.com/axmolengine/spine-axmol | Spine Runtimes License Agreement, Copyright (c) 2013-2025 Esoteric Software LLC | header of each file |
| The mod loader (built in when `OPENDASH_GEODE` is on), `engine/overlay/axmol/base/GDKeyCodes.h` (key code enum) | Geode SDK, https://github.com/geode-sdk/geode | Boost Software License 1.0 | `engine/LICENSE-geode.txt` |
| TulipHook, result, mat-json (linked with the mod loader) | https://github.com/geode-sdk/TulipHook, https://github.com/geode-sdk/result, https://github.com/geode-sdk/json | Boost Software License 1.0 | upstream repositories |
| nontype_functional (linked with the mod loader) | https://github.com/geode-sdk/nontype_functional | BSD-2-Clause, Copyright (c) 2022, Zhihao Yuan | upstream repository |
| asp, arc, qsox (linked with the mod loader) | https://github.com/dankmeme01/asp2, https://github.com/dankmeme01/arc, https://github.com/dankmeme01/qsox | MIT, Copyright (c) 2026 dank_meme (asp, arc), Copyright (c) 2025 dankmeme01 (qsox) | upstream repositories |
| ordered-map (linked with the mod loader) | https://github.com/geode-sdk/ordered-map | MIT, Copyright (c) 2017 Thibaut Goetghebuer-Planchon | upstream repository |
| simdutf (linked with the mod loader) | https://github.com/simdutf/simdutf | MIT or Apache-2.0, Copyright 2021 The simdutf authors | upstream repository |
| Capstone (linked with the mod loader) | Capstone, http://www.capstone-engine.org | BSD-3-Clause, Copyright (c) 2013, COSEINC; LLVM parts: University of Illinois/NCSA, Copyright (c) 2003-2013 University of Illinois at Urbana-Champaign | upstream `LICENSE.TXT`, `LICENSE_LLVM.TXT` |
| minizip-ng (linked with the mod loader) | https://github.com/geode-sdk/minizip-ng | zlib | upstream `LICENSE` and file headers |
| md4c (linked with the mod loader) | https://github.com/mity/md4c | MIT, Copyright © 2016-2024 Martin Mitáš | upstream repository |
| curl headers (the mod loader's web build) | curl, https://curl.se | curl, Copyright (C) Daniel Stenberg, et al. | https://curl.se/docs/copyright.html |
| `game/Source/external/json.hpp` | JSON for Modern C++ 3.11.2, https://github.com/nlohmann/json | MIT, Copyright 2013-2022 Niels Lohmann | https://github.com/nlohmann/json |
| `game/Source/external/fast_float.h`, fast_float (linked with the mod loader) | fast_float, https://github.com/fastfloat/fast_float | MIT or Apache-2.0 (the mod loader's copy also Boost Software License 1.0), Copyright (c) 2021 The fast_float authors | header of `fast_float.h` |
| `game/proj.android/gradlew`, `gradlew.bat`, `gradle/wrapper/` | Gradle wrapper, https://gradle.org | Apache-2.0, Copyright © 2015 the original authors | https://www.apache.org/licenses/LICENSE-2.0 |
| `game/Content/cacert.pem` | Mozilla CA certificate list, https://wiki.mozilla.org/CA | MPL-2.0 | https://www.mozilla.org/MPL/2.0/ |
