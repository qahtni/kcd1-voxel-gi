/* the rows in Options > Advanced Graphics; the ini file keeps the values (read by kcd_menu.h) */
static const row_t ROW[] = {
    { "SW_KVGI", "r_VoxelGI", "Voxel Lighting", "Coloured bounce light and reflections from the whole scene, not only from what is on screen. Off: the game's own lighting. Takes effect at once.", L"Preset", 1,
      { { 0, "Off" }, { 1, "Performance" }, { 2, "Balanced" }, { 3, "Quality" }, { 0, 0 } } },
    { "SW_KVGIREF", "r_VoxelGIReflections", "Voxel Reflections", "How sharp reflections of things outside the picture are. Needs Voxel Lighting.", L"Reflections", 2,
      { { 0, "Soft" }, { 1, "Sharp" }, { 2, "Very Sharp" }, { 0, 0 } } },
    { "SW_KVGIDIST", "r_VoxelGIDistance", "Voxel Distance", "How far light and reflections are traced. Needs Voxel Lighting.", L"Distance", 40,
      { { 16, "16 m" }, { 24, "24 m" }, { 40, "40 m" }, { 64, "64 m" }, { 0, 0 } } },
    { "SW_KVGISSR", "r_VoxelGISSR", "Screen Reflections", "Reflections of what is on screen: wet ground, floors, armour. Improved: they reach further and are cleaner. Needs Voxel Lighting.", L"SSR", 1,
      { { 0, "Original" }, { 1, "Improved" }, { 0, 0 } } },
};
static int row_off(int r) { return r == 3 && !(g_at[A_SSRCALL] && g_at[A_SSRPASS] && g_at[A_DEPTHSRV]); }   /* nothing behind it in this build of the game */
