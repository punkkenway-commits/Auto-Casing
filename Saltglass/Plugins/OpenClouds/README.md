# OpenClouds, the parts SALTGLASS uses

From [OpenLevelKit/OpenClouds](https://github.com/OpenLevelKit/OpenClouds), commit `c697e205d88212ccb6e7d89f927c500c3751b8ad`,
under the MIT license in `LICENSE`. The files are unchanged; only `OpenClouds.uplugin` is shorter.

- `Content/Native/T_Vapour`, `Content/Sky/T_Weather`: the noise volume and the weather map.
- `Shading/*.hlsl`: density of the clouds and of the rain under them, and how they scatter light.

`Content/Python/saltglass_materials.py` builds `M_SgOpenClouds` from these. Left out: its sky actor with its own sun and
atmosphere (the game has a sky of its own), its rain streaks (made for a slow camera) and its editor tools.
The console command `sg.OpenClouds 0` goes back to the game's own clouds.
