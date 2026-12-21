# Changelog

## [0.2.0](https://github.com/wavemoran/openslate/compare/v0.1.0...v0.2.0) (2026-12-20)


### Features

* **site:** show a 3D render on the home page ([#15](https://github.com/wavemoran/openslate/issues/15)) ([289f45d](https://github.com/wavemoran/openslate/commit/289f45da35a7c963ace3b3034caecda1530a889f))
* **ui:** underline 6 and 9 so they can't be mixed up ([#14](https://github.com/wavemoran/openslate/issues/14)) ([bfa508b](https://github.com/wavemoran/openslate/commit/bfa508b444de210f377b609b1625dfab805fed84))


### Documentation

* point to the first release and browser installer ([#12](https://github.com/wavemoran/openslate/issues/12)) ([fd331cd](https://github.com/wavemoran/openslate/commit/fd331cd555007e5c57894aa1647a2a6edb34820e))

## 0.1.0 (2026-12-20)


### ⚠ BREAKING CHANGES

* **core:** rework the core into a Star Wars: Unlimited damage counter

### Features

* **assets:** generate the UI fonts and aspect icon images ([8231a96](https://github.com/wavemoran/openslate/commit/8231a96d9549618502fc015bf8c83eccd6cb8fef))
* **battery:** show the level from the PMIC's fuel gauge ([b22cc69](https://github.com/wavemoran/openslate/commit/b22cc69da6e673b064ac1eb23f1c745200efd8b2))
* **brand:** switch to the slate mark, the sibling of OpenPuck's Split Duel ([03fb8f1](https://github.com/wavemoran/openslate/commit/03fb8f121e619f0ad6e75f525e1569584d739fb0))
* **case:** add a printable case with flex and plunger power buttons ([#8](https://github.com/wavemoran/openslate/issues/8)) ([fb4bf9f](https://github.com/wavemoran/openslate/commit/fb4bf9f5016a6469157194cd046e3d9196980450))
* **core:** rework the core into a Star Wars: Unlimited damage counter ([b98fe61](https://github.com/wavemoran/openslate/commit/b98fe61e75de727fc2577f5b9ab27173da53e9de))
* **counter:** a hold is one jump of 5; drags no longer count ([826e27c](https://github.com/wavemoran/openslate/commit/826e27cec2b1e7b3beabf830c33ab964b9dfece0))
* ESP-IDF app scaffold with display, touch and the boot screen ([64a0c3f](https://github.com/wavemoran/openslate/commit/64a0c3f856972732172058122bce2bef149865f1))
* **game:** keep the timer when the game is reset ([cc68ba7](https://github.com/wavemoran/openslate/commit/cc68ba7d757947524b9dbfaf5cd7c14822796090))
* host-tested 1-4 player core, brand assets and project scaffold ([53f2b84](https://github.com/wavemoran/openslate/commit/53f2b84f43280031056b9db778ed31e8376a7a25))
* **hub:** a hub hold always faces the near seats ([cf5fe88](https://github.com/wavemoran/openslate/commit/cf5fe88057c0f870f0797d09f2c3c1d76be9842b))
* new default players Rey, Kylo Ren, Osha and Darth Sidious ([10d1fe2](https://github.com/wavemoran/openslate/commit/10d1fe26e61ca913c465bce1fb6fb429cc82a9dd))
* **power:** charging screen when USB switches the board on ([722bd23](https://github.com/wavemoran/openslate/commit/722bd238c0359c97040c5685139387c42f5e8dec))
* **power:** end on the charging screen when switched off on USB ([45e2a08](https://github.com/wavemoran/openslate/commit/45e2a082dac85b1bb755f7890b7b84bc19ce3f2e))
* **power:** light sleep between touch and key reads ([ffd1111](https://github.com/wavemoran/openslate/commit/ffd1111d9d7d53ab7f144834ade33d7d4796ce2f))
* **power:** short press goes back, a 2 s hold switches off ([4a9e115](https://github.com/wavemoran/openslate/commit/4a9e115b7c5d1697a6dc7958600cb7161dfb35eb))
* **power:** switch off after the auto-off time ([5c5f2b0](https://github.com/wavemoran/openslate/commit/5c5f2b08f82b743ae38d24697838bcc34213c7c7))
* put P1 and P2 at the near seats and favor them on hub holds ([4c76ee9](https://github.com/wavemoran/openslate/commit/4c76ee949a75a57cc2b4e2658a1fddfdb59b3611))
* save settings, player defaults, the game and history to flash ([5be5602](https://github.com/wavemoran/openslate/commit/5be5602360f86e2b4036836f6158d9832feeb003))
* **settings:** auto-off steps of 5, 15, 30, 60 and 90 minutes ([7578496](https://github.com/wavemoran/openslate/commit/75784964fb3b6b60bde34cf5b6198d2550fa9fb3))
* **settings:** auto-off up to 90 minutes, rolling over both ways ([be88f21](https://github.com/wavemoran/openslate/commit/be88f21e174348306bce980c0c944a98c154f264))
* **settings:** let both 2-player sides face player 1 ([a383227](https://github.com/wavemoran/openslate/commit/a38322754496f11bdc03581134da55769818a5a9))
* **settings:** option to hide player names ([cf3bd11](https://github.com/wavemoran/openslate/commit/cf3bd1163251e745401be817be4cda75f589a39c))
* **setup:** move 2P facing to Game setup ([7b163f2](https://github.com/wavemoran/openslate/commit/7b163f2f1bc11ac02e93f29b583ddaa8c5487bcd))
* **site:** add assembly pictures and part links ([#11](https://github.com/wavemoran/openslate/issues/11)) ([c0045b6](https://github.com/wavemoran/openslate/commit/c0045b61ae7c85793581d8c9f35ec42112d9c108))
* **site:** add the website and browser installer ([#10](https://github.com/wavemoran/openslate/issues/10)) ([da496b5](https://github.com/wavemoran/openslate/commit/da496b50503644530d4ba32f617db1b021dd0580))
* start with one player on a fresh install ([#9](https://github.com/wavemoran/openslate/issues/9)) ([9cd931e](https://github.com/wavemoran/openslate/commit/9cd931eae83dc5273d80b3302aa9289abfc5beab))
* **timer:** quick buttons for 55 and 75 minutes ([a13be07](https://github.com/wavemoran/openslate/commit/a13be0742c2339604f2f4009ed76d1a83989b56b))
* **timer:** roll the length over between 5 and 90 minutes ([937033e](https://github.com/wavemoran/openslate/commit/937033eb4ae9cd0d16b42c82d8369c78cf7bb6cb))
* **touch:** count two fingers at once ([93e317c](https://github.com/wavemoran/openslate/commit/93e317cb7d01629f1c31b9e2ba8ebe140b155008))
* **ui:** card framework with Reset, Game setup, Timer and Settings ([cca6c03](https://github.com/wavemoran/openslate/commit/cca6c03642b77bfee68e2ec00db3b4b33e0d3a40))
* **ui:** counter board, panels, hub and 1P controls ([aaa69b5](https://github.com/wavemoran/openslate/commit/aaa69b5d9a7c3dc9941dd8032e5fcec182fec501))
* **ui:** History, Player, name keyboard and Custom color cards ([913b67f](https://github.com/wavemoran/openslate/commit/913b67f6d1b1878b76bcc5b3c916662f2128802c))
* **ui:** larger aspect icons in 1-player mode ([2741566](https://github.com/wavemoran/openslate/commit/27415665b33855ad021fae61ff0a47d7ce3c27b4))
* **ui:** larger damage numbers for 1 and 2 players ([d1de1a2](https://github.com/wavemoran/openslate/commit/d1de1a292ae2a4c0a90581b5f1dd638c5116f560))
* **ui:** larger names, numbers and icons for 1 and 2 players ([9aa24bd](https://github.com/wavemoran/openslate/commit/9aa24bd8567d488d848bbd36a3fd0f6956a1da08))
* **ui:** larger player name in 1-player mode ([ecf3f50](https://github.com/wavemoran/openslate/commit/ecf3f5054c147ef183ec3ee829dca680007af541))
* **ui:** larger, higher numbers and larger icons for 2 players ([7655e14](https://github.com/wavemoran/openslate/commit/7655e14cbb2bc2e6d3799c13f8e791b97a0a7732))
* **ui:** ring menu that faces its opener, with back ([77790b6](https://github.com/wavemoran/openslate/commit/77790b674436c8a0fcc9caa9614e58beacb87a42))
* **ui:** show the battery in the hub for 3 and 4 players ([539262f](https://github.com/wavemoran/openslate/commit/539262ff1508420c560744c3a94dc5c7ef7b0f8c))
* **ui:** show the logo over the battery when the timer is off ([a0bb1cb](https://github.com/wavemoran/openslate/commit/a0bb1cb2d060bdb33c586161d1fd3e578f1b55c1))


### Bug Fixes

* **display:** light the first frame only once the panel shows it ([dca60ba](https://github.com/wavemoran/openslate/commit/dca60bad13825e1cb655cf2ddb823cb38c8beb3e))
* **display:** set expander pin directions before their levels ([bc4c365](https://github.com/wavemoran/openslate/commit/bc4c365a4ca05db9b14d0065795a03b6b82b9762))
* **layout:** build cleanly with GCC's conversion warnings ([6fd6b1d](https://github.com/wavemoran/openslate/commit/6fd6b1dc6acdf775ea0a66cd2c69b8252ec311fb))
* **power:** keep the backlight dark at power-on and restart ([a0b714d](https://github.com/wavemoran/openslate/commit/a0b714d5c83982e0b6f5a22375a2167d6b14c337))
* **ring:** place the far ring's mark from its real height ([e2228b5](https://github.com/wavemoran/openslate/commit/e2228b594bc2637e64542c449df6402bfb5a9b93))
* **touch:** a held finger survives reads garbled by the key poll ([df706f1](https://github.com/wavemoran/openslate/commit/df706f1e30c6ca5bca6c8a1a09904c0ad9d5be3f))
* **touch:** release on the lift event and drop the point after a garbled read ([00bfa5f](https://github.com/wavemoran/openslate/commit/00bfa5fb51ecbf7d393d16271e7fa859a84c7981))
* **touch:** treat a short dropout of a held finger as still pressed ([fb4b904](https://github.com/wavemoran/openslate/commit/fb4b904fdd2ff42ddbaa3a64fa7ea68635f02e07))
* **ui:** drop the dim seams from the power-off screen ([774672f](https://github.com/wavemoran/openslate/commit/774672f571ab794d5df68a3c3416309f0a709c02))
* **ui:** going back from a card returns to the ring menu ([9d2bf58](https://github.com/wavemoran/openslate/commit/9d2bf588ad7d6f5a69f02da247f8011f73a4997f))
* **ui:** keep long player names clear of everything else ([c6a473e](https://github.com/wavemoran/openslate/commit/c6a473e6a7774c540fa112ba878106ff1dc10ba2))
* **ui:** solid black menu button and timer pill in 1P ([6201126](https://github.com/wavemoran/openslate/commit/62011269d799f716de3a52b9bec2d45698241633))


### Performance

* **display:** redraw only changed areas (DIRECT render mode) ([df5b212](https://github.com/wavemoran/openslate/commit/df5b212f267008262c01a7af874f96ae9d47aa8b))


### Documentation

* add hardware notes and the v0.1 UI design handoff ([2a5aa81](https://github.com/wavemoran/openslate/commit/2a5aa81898d6054a3101680ce022d11a62336a3c))
* **brand:** call it a damage counter in the tagline ([b789467](https://github.com/wavemoran/openslate/commit/b789467e37001635a8cbae3b14c2f76afd6d8dd7))
* bring every document up to date with the firmware ([0f95071](https://github.com/wavemoran/openslate/commit/0f95071101794fa8c33d03f54f2bab7e81aef90a))
* describe the working firmware for the public repository ([1ba37a0](https://github.com/wavemoran/openslate/commit/1ba37a01b722a301fbaef264eb2956af048625c3))
* **design:** allow narrower keys for the portrait name keyboard ([a8dff36](https://github.com/wavemoran/openslate/commit/a8dff3612e0ab37dfbd76eb9da8cef87c33dc5b3))
* **design:** drop the T-shaped 3P layout for the 4P board with an empty seat ([9becee8](https://github.com/wavemoran/openslate/commit/9becee88e554665a1b5300c1e11e71de0cf446d4))
* **design:** record the owner's answers to the open questions ([06e911a](https://github.com/wavemoran/openslate/commit/06e911a885860ef75dca90ef541adf5e63d47380))
* **hardware:** charging screen verified on the board ([ae86206](https://github.com/wavemoran/openslate/commit/ae86206774d69cd035c2d09ddfea41e1b4a53926))
* **hardware:** light sleep verified on the board ([dec6ed7](https://github.com/wavemoran/openslate/commit/dec6ed75e86f8904000c2e709292edce04465926))
* **hardware:** note the battery pack ([96453cb](https://github.com/wavemoran/openslate/commit/96453cba7be5e9d185580412f074507fb5f938af))
* **hardware:** record the battery and charger settings ([e0690f8](https://github.com/wavemoran/openslate/commit/e0690f8bd47ed339efd23437c6c4c2a1f37bd6d3))
* **hardware:** record the view changes checked on the board ([8033c37](https://github.com/wavemoran/openslate/commit/8033c3735b6aad5646fbcc478e4df2a378eb5805))
* **hardware:** record what the first board showed ([6606a94](https://github.com/wavemoran/openslate/commit/6606a942ef28534fdc26a5cb8d8d92c2aa1a5316))
* **hardware:** startup flash fixed on the board ([71b6741](https://github.com/wavemoran/openslate/commit/71b67418fbcb74f5ce23394c02c147c20c2c968a))
* **hardware:** two-finger touch verified on the board ([5502dc7](https://github.com/wavemoran/openslate/commit/5502dc7cddc23e58fc9a65a2e051f2a07cfc20ff))
* **keyboard:** record the 123 page as decided ([227ad1a](https://github.com/wavemoran/openslate/commit/227ad1afd0b4b2552200481d6f4c37cc0d73e504))
