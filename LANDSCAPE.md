# Castle Grounds expedition

Peach's Castle and its original grounds occupy a fixed patch of the endless landscape. Climb the grassy banks around the lawn and walk over the crest into the wilderness. A continuous grass mesh joins the original perimeter to the streaming ground in the same area. The rear courtyard shares the grounds. Enter the walled garden through the rear hall door inside the castle. Grassy banks wrap around the outside walls. The courtyard fountain, trees, signs, and Big Booï¿½s Haunt entrance occupy the garden behind the main roof.

## Finding courses

The north-up expedition minimap sits in the bottom-left corner of the grounds and connected outdoor courses. The white marker with a red tip shows Mario's position and facing. Surveyed terrain stays on the map between visits. The dark grid shows unexplored ground. Each visited course has a colored star. The first unvisited course has a gold star, and the other unvisited courses stay hidden.

Tap **End** (the default **D-pad Down** binding) to open or close the fullscreen atlas. Hold that button and flick **C-Up** to zoom the corner minimap in or **C-Down** to zoom out. Release the map button to keep playing at that zoom. Right-drag to pan, scroll to zoom around the pointer, and read its world X and Z in the header. Click a star to set your waypoint. Click the same star again to resume automatic guidance. On a controller, pan with the stick, zoom with C-Up or C-Down, and select the star under the crosshair with A. The minimap's dotted line points toward your waypoint, even beyond its edge. The atlas pauses local gameplay while you browse.

Beyond the home meadow, temperature varies over roughly 41,000-unit intervals and grove density over 24,600-unit intervals. Terrain height, textures and vegetation blend between regions. Broad landings and ridges use a slope profile sampled from the castle lawn. Steeper wilderness faces show the original outdoor rock texture. The seed fixes the locations of outcrops, groves and encounters.

| Region | Scenery | Enemies |
| --- | --- | --- |
| Meadow | Bubbly trees, flower patches, butterflies and ponds | Goombas |
| Woodland | Denser tree cover, butterflies and outcrops | Piranha Plants |
| Forest | Dark grass, dense mixed trees, butterflies and circling owls | Woodland encounters |
| Dunes and desert oases | Wind-shaped sand ridges, stone outcrops and palm groves around desert pools | Fly Guys |
| Snow ridges | Snowy pines, stone outcrops, freezing water and walkable ice | Spindrifts |
| Mountain | Tall Tall Mountain cliff faces, sparse pines, cliffside springs and alpine basins | Spindrifts on high peaks, local biome enemies below |
| Volcano | Scorched foothills rise along conical flanks to a summit crater with a burning lava lake | Lava hazard |

Rivers carry swimming Mario around their bends. The current is strongest in the channel and eases near the banks. In the mountains, narrow springs spill down rock faces into the river below. Larger basins form in wetter regions. Water surfaces meet the carved terrain and Mario can swim in deeper sections. Cold open water drains health. Frozen stretches support Mario on slippery ice. Submerged rocks and plants break up the beds, with fish in deeper water, clams in temperate pools and occasional Skeeters on lakes or ponds. Boulders are static pieces of textured collision geometry. Generated banks allow uphill walking to 42 degrees before the usual steep-slope check takes over.

The central grounds are safe from generated encounters. Outside that buffer, each block of four sites can hold one enemy, with a maximum of nine encounter sites in the loaded window. Sites stay populated while nearby, so crossing a streaming boundary keeps surviving enemies in place.

The castle star pause screen shows the current biome in the lower left. Press the mapped C-Left or C-Right button there to decrease or increase terrain view distance. The same setting is available under Display as **Terrain view distance**. The default is nine terrain tiles in each direction (about 18,400 units). The range is three to twelve tiles.

On Windows, run **Play Landscape.cmd**, then host a game and select a save. On first launch the script copies the US ROM from your existing CoopDX profile into `landscape-profile` beside the launcher. The expedition starts with fresh save slots and stores its progress there between launches. Other players need this fork for the expedition. Terrain and encounter sites are deterministic across clients. Each client simulates the enemies in its own loaded window, so enemy defeats are local in this prototype.

To rebuild from an MSYS2 MinGW64 shell, run `make -j8 EXE=build/us_pc/castle-expedition.exe` in the repository root. The executable is `build/us_pc/castle-expedition.exe`.
