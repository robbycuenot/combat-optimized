/* The display settings panel over the pause menu; the main menu has a screen of its own, settings_screens.h. Included by ui_widget.c. */
enum { PORT_PANEL_ROWS = 7 };		/* the intro film is no question in the middle of a game */
static struct { boolean open; short row; unsigned long held, since; } port_panel;
static char const *const port_panel_names[PORT_PANEL_ROWS] = { "Resolution", "Shape", "Frame counter", "Target frame rate", "Detail", "Smoke", "Graphics chip" };
static char const *const port_panel_values[PORT_PANEL_ROWS][5] = { { PORT_WITH_1080("1080p",) "720p", "540p", "480p" }, { "16:9", "4:3 bars", "4:3 direct" }, { "Off", "On" }, { "30 fps", "60 fps" }, { "Full", "Dynamic", "Reduced" }, { "Full", "Light" }, { "233 MHz", "266 MHz" } };
static char const *const port_panel_help[PORT_PANEL_ROWS + 1] = {
	"Fewer lines run faster. Changing this needs a restart.", "4:3 runs faster. Direct: 960x720 itself, for Stellar. Needs a restart.", "Shows pictures per second in the corner.",
	"30 is steadier, 60 is smoother." PORT_WITH_1080(" 1080p always runs at 30."), "Dynamic: coarser only when the target would be missed.",
	"Light: thinner smoke, faster in big fights.", "266 MHz is faster and warmer. 233 MHz is the original speed.", "Starts the game again with the new picture." };
/* the pause menu is kept under the number of the controller that paused, which need not be the first */
static struct widget_instance *port_panel_pause_menu(void)
{
	struct widget_instance *widget; char const *name; short i;
	if (we_are_at_the_main_menu) return NULL;
	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
	{
		if (!(widget = widget_globals.active_widgets[i]) || widget->widget_is_error_dialog || !(name = tag_get_name(widget->ui_widget_tag_index))) continue;
		if (!strcmp(name, SOLO_PAUSE_GAME_WIDGET_NAME) || !strcmp(name, SOLO_SPLIT_SCREEN_PAUSE_GAME_WIDGET_NAME)) return network_game_is_active() ? NULL : widget;
	}
	return NULL;
}
/* Y opens and closes the panel there. The game would remember the press and change the weapon afterwards */
boolean port_panel_allowed(void) { return port_panel_pause_menu() != NULL; }
/* TRUE: the panel took the buttons */
static boolean port_panel_process(void)
{
	enum { up = 1, down = 2, left = 4, right = 8, a = 16, b = 32, y = 64 };
	unsigned long now = 0, new_; short i, rows, count;

	port_setup_frame();
	if (!we_are_at_the_main_menu && game_time_get() > 90) port_settings_proven();
	if (!port_panel_allowed()) { port_panel.open = FALSE; port_panel.held = ~0ul; return FALSE; }
	for (i = 0; i < MAXIMUM_GAMEPADS; i++) if (input_has_gamepad(i))
	{
		struct gamepad_state const *pad = input_get_gamepad_state(i); point2d const *stick = &pad->sticks[0];
		if (pad->buttons[_gamepad_binary_button_dpad_up] || stick->y > 18000) now |= up;
		if (pad->buttons[_gamepad_binary_button_dpad_down] || stick->y < -18000) now |= down;
		if (pad->buttons[_gamepad_binary_button_dpad_left] || stick->x < -18000) now |= left;
		if (pad->buttons[_gamepad_binary_button_dpad_right] || stick->x > 18000) now |= right;
		if (pad->buttons[_gamepad_analog_button_a]) now |= a;
		if (pad->buttons[_gamepad_analog_button_b]) now |= b;
		if (pad->buttons[_gamepad_analog_button_y]) now |= y;
	}
	new_ = now & ~port_panel.held;
	if (now != port_panel.held) port_panel.since = widget_globals.current_system_milliseconds;
	else if (port_panel.open && (now & (up | down)) && widget_globals.current_system_milliseconds - port_panel.since > 400) { new_ = now & (up | down); port_panel.since += 120; }
	port_panel.held = now;

	if (!port_panel.open)
	{
		if (!(new_ & y)) return FALSE;
		port_panel.open = TRUE; port_panel.row = 0;
		ui_play_audio_feedback_sound(_audio_feedback_forward);
		return TRUE;
	}
	rows = PORT_PANEL_ROWS + (port_settings_restart_needed() ? 1 : 0);
	if (port_panel.row >= rows) port_panel.row = rows - 1;
	if (new_ & up) port_panel.row = (port_panel.row + rows - 1) % rows;
	if (new_ & down) port_panel.row = (port_panel.row + 1) % rows;
	if (new_ & (up | down)) ui_play_audio_feedback_sound(_audio_feedback_cursor);
	if (port_panel.row < PORT_PANEL_ROWS && (new_ & (left | right | a)) && !(port_panel.row == PORT_ROW_RATE && PORT_IS_1080(port_choice_get(0))))
	{
		count = !port_panel.row ? PORT_SIZES : port_panel.row == S_detail || port_panel.row == S_shape ? 3 : 2; port_choice_set(port_panel.row, (port_choice_get(port_panel.row) + (new_ & left ? count - 1 : 1)) % count);
		port_settings_apply();
		ui_play_audio_feedback_sound(_audio_feedback_cursor);
	}
	else if (port_panel.row == PORT_PANEL_ROWS && (new_ & a)) { port_settings_save(); port_settings_restart(); }
	if (new_ & (b | y)) { port_panel.open = FALSE; { extern void port_settings_trial(void); port_settings_trial(); } port_settings_save(); ui_play_audio_feedback_sound(_audio_feedback_backward); }
	return TRUE;
}
static void port_panel_text(short x0, short y0, short x1, short justification, unsigned long color, char const *text)
{
	static wchar_t wide[128]; rectangle2d r; real_argb_color c; short i;
	for (i = 0; text[i] && i < 127; i++) wide[i] = text[i];
	wide[i] = 0; r.x0 = x0; r.x1 = x1; r.y0 = y0; r.y1 = y0 + 40;
	c.alpha = (color >> 24) / 255.f; c.red = (color >> 16 & 255) / 255.f; c.green = (color >> 8 & 255) / 255.f; c.blue = (color & 255) / 255.f;
	draw_string_set_draw_mode(tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME), NONE, justification, 0, &c);
	draw_string_set_indents(0, 0); draw_string_set_tab_stops(NULL, 0);
	rasterizer_draw_unicode_string(&r, NULL, NULL, 0, wide);
}
static void port_panel_quad(short x0, short y0, short x1, short y1, unsigned long color) { rectangle2d r; r.x0 = x0; r.x1 = x1; r.y0 = y0; r.y1 = y1; draw_quad(&r, color); }
static void port_panel_render(short player)
{
	struct widget_instance *menu = port_panel_pause_menu();
	enum { L = 90, R = 550, T = 70, H = 30 }; short i, rows, y; float anchor = port_anchor; int locked = port_anchor_locked;
	if (!menu || menu->local_player_index != player || tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME) == NONE) return;
	port_anchor = 0.f; port_anchor_locked = TRUE;
	if (!port_panel.open) port_panel_text(200, 446, 440, _text_justification_center, 0xb0a8d0ff, "Y  Display settings");
	else
	{
		rows = PORT_PANEL_ROWS + (port_settings_restart_needed() ? 1 : 0);
		port_panel_quad(L, T, R, 420, 0xe0061024); port_panel_quad(L, T, R, T + 2, 0xff4a7fc0); port_panel_quad(L, 418, R, 420, 0xff4a7fc0);
		port_panel_text(L, T + 12, R, _text_justification_center, 0xffa8d0ff, "DISPLAY SETTINGS");
		for (i = 0; i < rows; i++)
		{
			boolean on = i == port_panel.row; unsigned long color = on ? 0xffffffff : 0xff90b8e8;
			y = T + 44 + i * H;
			if (on) port_panel_quad(L + 12, y - 4, R - 12, y + H - 6, 0x80305c98);
			if (i == PORT_PANEL_ROWS) port_panel_text(L, y, R, _text_justification_center, on ? 0xffffffff : 0xffffd070, "Restart the game now");
			else
			{
				port_panel_text(L + 26, y, 340, _text_justification_left, color, port_panel_names[i]);
				port_panel_text(340, y, R - 26, _text_justification_right, color, port_panel_values[i][i == PORT_ROW_RATE && PORT_IS_1080(port_choice_get(0)) ? 0 : port_choice_get(i)]);
			}
		}
		port_panel_text(L, 350, R, _text_justification_center, 0xffc0d4ec, i > 0 && port_panel.row < PORT_PANEL_ROWS + 1 ? port_panel_help[port_panel.row] : "");
		if (port_settings_restart_needed()) port_panel_text(L, 370, R, _text_justification_center, 0xffffd070, "Restarting loses progress since the last checkpoint.");
		port_panel_text(L, 392, R, _text_justification_center, 0xff90b8e8, "Left / Right: change     B: save and close");
	}
	port_anchor = anchor; port_anchor_locked = locked;
}
