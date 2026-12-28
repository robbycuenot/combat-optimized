/* definitions for globals that the decompilation only declares (they were common symbols in the original) */
#include "cseries.h"
#include "cseries_windows.h"
#include "errors.h"
#include "camera/director.h"
#include "render/render.h"
#include "objects/object_types.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "ai/ai_debug.h"
#include "interface/ui_widget.h"
#include "game/game_engine.h"
#include "shell/shell_windows.h"
#define DEF(n) __typeof__(n) n
DEF(blip_player_index);
DEF(center_point);
DEF(debug_render_freeze);
DEF(director_camera_scripted);
DEF(first_object_type_definition);
DEF(global_address);
DEF(global_d3d_caps);
DEF(global_key);
DEF(global_key_id);
DEF(global_nonce);
DEF(global_temporary_render_color);
DEF(global_window_parameters);
DEF(local_player_index_for_draw_string_and_hack_in_icons);
DEF(pixel_shader);
DEF(rasterizer_frame_statistics);
DEF(rasterizer_lights);
DEF(rasterizer_model_cortana_hack);
DEF(renderstate_table);
DEF(server_transport_globals);
DEF(texture_table);
DEF(texturestagestate_table);
DEF(timeout_for_endgame_sound);
DEF(ui_plasma_effect_color);
DEF(window_globals);
