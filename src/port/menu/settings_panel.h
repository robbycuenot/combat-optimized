/* The display settings in a level or a match: SETTINGS in the pause menu opens the same rows, explanations and question as in the main menu.
   A level's file has none of the main menu's pieces, so the page is made from those of the pause menu, each time the game is paused.
   Included by ui_widget.c after settings_screens.h, whose tables and functions it uses: the two are never there at the same time. */
#define PORT_PG "ui\\shell\\solo_game\\pause_game\\"
#define PORT_PM "ui\\shell\\multiplayer_game\\pause_game\\"
enum { PORT_PAUSE_ROWS = 8, PORT_PAUSE_ITEMS = 5 }; /* the intro film is no question in the middle of a game */
/* who pauses, and in what window. In a match every player has a menu of their own, and the game goes on behind it */
enum { PORT_PAUSE_ALONE, PORT_PAUSE_HALF, PORT_PAUSE_MATCH, PORT_PAUSE_MATCH_HALF, PORT_PAUSE_MATCH_QUARTER, PORT_PAUSE_KINDS };
static char const *const port_pause_menus[PORT_PAUSE_KINDS] = { PORT_PG "pause_game", PORT_PG "pause_game_split_screen", PORT_PM "1p_pause_game",
	PORT_PM "2p_pause_game", PORT_PM "4p_pause_game" };
static char const *const port_pause_lists[3] = { PORT_PG "pause_list", PORT_PG "coop_pause_list", PORT_PM "mp_pause_list" };
static short const port_pause_items[3] = { PORT_PAUSE_ITEMS, PORT_PAUSE_ITEMS, 3 };
static char const *const port_text_pause[] = { "SETTINGS", "DISPLAY SETTINGS", NULL };
static char const *const port_text_pause_ask[] = { "The game must restart.\rCAMPAIGN goes on from\rthe last checkpoint.\rRestart now?",
	"The game must restart.\rThis level starts over.\rRestart now?", /* a level played by two is never kept, in the original either */
	"The game must restart.\rThis console leaves\rthe match.\rRestart now?", NULL };
static struct child_widget_reference port_pause_child[3][PORT_PAUSE_ITEMS], *port_pause_was[3];
static struct {
	short kind;
	short x, w; /* the box in the player's window */
	short y, h, rows, pitch, help; /* where things are, from the top of that window */
	short edge; /* from the box's side to the words */
	short choice, choice_w;
} port_page;

static boolean port_menus_closed(void)
{
	short i;
	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		if (widget_globals.active_widgets[i] || widget_globals.widget_stack[i]) return FALSE;
	return TRUE;
}
/* In a match the game goes on behind the menus, and the sticks and buttons move the player all the while: the original wants no more than up and
   down for its two lines. Our page needs left and right and is read for longer, so whoever has it open stands still (player_control.c) */
boolean port_page_has_pad(short gamepad_index)
{
	struct widget_instance *widget = widget_globals.active_widgets[gamepad_index];
	long n = widget ? widget_instance_get_topmost_parent(widget)->ui_widget_tag_index - PORT_TAG_BASE : NONE;
	return !we_are_at_the_main_menu && n >= 0 && n < PORT_WIDGETS;
}
#define PORT_TEXT_FOV_NARROW "Shows more, all of it smaller.\rScopes stay as they were."
#define PORT_TEXT_FOV_NARROW_LESS "Shows less, all of it larger.\rScopes stay as they were."
/* at every pause: the line SETTINGS in the game's own menu. The page itself is made when somebody opens it, for that player's window */
static void port_pause_make(short kind)
{
	enum { run = 1 << _event_handler_run_function_bit };
	struct ui_widget_definition *d;
	struct child_widget_reference *c;
	short i, last = port_pause_items[kind] - 1;
	long list;

	if (kind == PORT_PAUSE_MATCH && !port_menus_closed()) return; /* made for the player who paused first */
	if (!port_idle_pages_take(&port_idle_menus)) return; /* the pause menu is the game's own then, without our line */
	port_screens_ok = TRUE;
	port_refs = port_chars = port_children = port_events = 0;
	port_keep_choices = FALSE;
	port_strings(T_items, port_text_pause);
	port_copy(W_display_item, kind == PORT_PAUSE_MATCH ? PORT_PM "resume_game_button" : PORT_PG "resume_game_button");
	port_label(W_display_item, T_items, 0);
	port_on(W_display_item, _widget_event_button_a, run, PORT_EVENT_PANEL, NONE);
	list = PORT_LOADED(port_pause_lists[kind]);
	if (!port_screens_ok || list == NONE)
	{
		port_log("!pause menu: a piece is missing, left as it was");
		return;
	}
	d = ui_widget_definition_get(list);
	c = port_pause_child[kind];
	if (d->child_widget_references.address == c || d->child_widget_references.count != last) return; /* done since the level was loaded */
	memcpy(c, d->child_widget_references.address, (last - 1) * sizeof *c);
	memcpy(c + last, (struct child_widget_reference *)d->child_widget_references.address + last - 1, sizeof *c);
	c[last - 1] = c[0];
	c[last - 1].ui_widget_tag.index = PORT_ID(W_display_item);
	for (i = 0; i <= last; i++) c[i].vertical_offset = kind == PORT_PAUSE_MATCH ? 26 * i - 18 : 24 * i - 2; /* five where four were 28 apart; three in the middle of the box */
	port_pause_was[kind] = d->child_widget_references.address;
	d->child_widget_references.address = c;
	d->child_widget_references.count = last + 1;
}
/* FALSE: another player of the match has it open. There is one page and one set of choices */
static boolean port_panel_make(struct widget_instance *widget)
{
	enum { run = 1 << _event_handler_run_function_bit };
	struct ui_widget_definition *d, *modal;
	struct child_widget_reference *c;
	long from = widget_instance_get_topmost_parent(widget)->ui_widget_tag_index, index, accept;
	short i, kind;
	boolean match, small;
	char const *ask;

	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		if (widget_globals.widget_stack[i]) return FALSE;
	for (kind = 0; kind < PORT_PAUSE_KINDS && PORT_LOADED(port_pause_menus[kind]) != from; kind++);
	if (kind == PORT_PAUSE_KINDS) return FALSE;
	match = kind >= PORT_PAUSE_MATCH;
	small = kind != PORT_PAUSE_ALONE && kind != PORT_PAUSE_MATCH;
	port_page.kind = kind;
	port_page.x = 64;
	port_page.w = 512;
	port_page.edge = 24;
	port_page.choice = 290;
	port_page.choice_w = 200;
	if (kind == PORT_PAUSE_MATCH_QUARTER)
	{
		port_page.x = 12;
		port_page.w = 296;
		port_page.edge = 14;
		port_page.choice = 166;
		port_page.choice_w = 124;
	}
	port_page.y = small ? 5 : 76;
	port_page.h = small ? 231 : 324;
	port_page.rows = small ? 28 : 32;
	port_page.pitch = small ? 16 : 27;
	port_page.help = small ? 160 : 249;

	/* what port_pause_make made stays where it is: the menus that are open use it */
	port_refs = 2;
	port_chars = sizeof "SETTINGS" + sizeof "DISPLAY SETTINGS";
	port_children = 0;
	port_events = 1;
	port_keep_choices = FALSE;
	port_strings(T_labels, port_text_labels);
	port_strings(T_help, port_text_help);
	{ /* two lines of help fit here; in a quarter of the screen they are short */
		static struct {
			short at;
			char const *text;
		} const narrow[] = { { 0, "Experimental, often about 15 FPS.\r720P or 480P is better for playing." },
			{ 1, "Note: lock to 30FPS for the\rmost consistent experience." }, { 2, "Perfect integer scaling for\r1080p / 4K TVs." },
			{ 5, "4:3 picture with bars at the sides." }, { 6, "Direct 4:3 output. May look\rstretched on modern TVs." },
			{ 10, "Steadier than 30 in big fights.\rSlower to answer the controls." },
			{ 14, "Full detail, but coarser for a\rmoment in big fights." },
			{ 20, PORT_TEXT_FOV_NARROW_LESS }, { 21, PORT_TEXT_FOV_NARROW_LESS },
			{ 23, PORT_TEXT_FOV_NARROW }, { 24, PORT_TEXT_FOV_NARROW }, { 25, PORT_TEXT_FOV_NARROW } };
		static char const *const wide = "Experimental and slow, often about 15 FPS.\r720P or 480P is better for playing.";
		char const *text[NUMBEROF(narrow) + 1];
		struct unicode_string_list_string_reference *all = port_list[T_help - PORT_WIDGETS].string_references.address, *of;
		short n = kind == PORT_PAUSE_MATCH_QUARTER ? NUMBEROF(narrow) : 1;
		for (i = 0; i < n; i++) text[i] = n == 1 ? wide : narrow[i].text;
		text[n] = NULL;
		port_strings(T_intro, text);
		of = port_list[T_intro - PORT_WIDGETS].string_references.address;
		for (i = 0; i < n; i++) all[narrow[i].at] = of[i];
	}
	port_strings(T_ask, port_text_pause_ask);
	port_strings(T_hint, port_text_hint);
	for (i = 0; i < PORT_PAUSE_ROWS; i++) port_strings(T_choice + i, port_text_choice[i]);

	port_copy(W_display, port_pause_menus[kind])->controller_index = _widget_controller_any; /* who paused; the game's own says the first, and
	                               gives the number when it opens it. B goes back when nothing else is said */
	port_add(W_display, PORT_ID(W_display_list), 0, 0);
	port_add(W_display, PORT_ID(W_display_header), port_page.x + port_page.edge - 9, port_page.y + (small ? 2 : 4));
	accept = PORT_LOADED(PORT_MM "=accept_sm");
	if (match)
	{ /* the levels of matches have fewer pieces */
		port_copy(W_setup, PORT_MM "=select_sm")->string_list_index = 9; /* =OK */
		accept = PORT_ID(W_setup);
	}
	port_add(W_display, PORT_LOADED(PORT_MM "b_butn_sm"), port_page.x + port_page.edge - 1, port_page.y + port_page.h - 25);
	port_add(W_display, PORT_LOADED(PORT_MM "=cancel_sm"), port_page.x + port_page.edge + 15, port_page.y + port_page.h - 25);
	port_add(W_display, PORT_LOADED(PORT_MM "a_butn_sm"), port_page.x + port_page.edge + 89, port_page.y + port_page.h - 25);
	port_add(W_display, accept, port_page.x + port_page.edge + 106, port_page.y + port_page.h - 25);
	d = port_copy(W_display_header, match ? PORT_PM "resume_game_button" : PORT_PG "mission_objectives_caption");
	port_label(W_display_header, T_items, 1);
	if (match)
	{
		d->background_bitmap.index = NONE;
		d->justification = _text_justification_left;
		d->bounds.x1 = 240;
		d->bounds.y1 = 22;
		d->hoffset = d->voffset = 0;
	}
	d = port_copy(W_display_list, match ? PORT_PM "mp_pause_list" : PORT_PG "pause_list");
	d->flags = 1 << _widget_pass_unhandled_events_to_children_bit | 1 << _widget_dpad_updown_tabs_thru_children_bit;
	d->bounds.x0 = d->bounds.y0 = 0;
	d->bounds.x1 = kind == PORT_PAUSE_MATCH_QUARTER ? 320 : 640;
	d->bounds.y1 = small ? 240 : 480;
	d->extended_description_widget_tag.index = PORT_ID(W_help);
	port_updates(W_display_list, 1, PORT_INPUT_DISPLAY);
	port_on(W_display_list, _widget_event_created, run, PORT_EVENT_CREATED, NONE);
	port_on(W_display_list, _widget_event_button_a, run, PORT_EVENT_ACCEPT, NONE);
	for (i = 0; i < PORT_PAUSE_ROWS; i++)
		port_add(W_display_list, PORT_ID(W_row + i), port_page.x, port_page.y + port_page.rows + port_page.pitch * i);
	for (i = 0; i < PORT_PAUSE_ROWS; i++)
	{
		d = port_copy(W_row + i, match ? PORT_PM "pause_dialog_bkd" : PORT_PG "pause_dialog_bkd");
		d->flags = 1 << _widget_pass_unhandled_events_to_children_bit;
		d->bounds.x1 = port_page.w;
		d->bounds.y1 = port_page.pitch;
		port_add(W_row + i, PORT_ID(W_label + i), 0, 0);
		port_add(W_row + i, PORT_ID(W_choice + i), port_page.choice, 0);
		d = port_copy(W_label + i, match ? PORT_PM "resume_game_button" : PORT_PG "resume_game_button");
		port_label(W_label + i, T_labels, i);
		d->background_bitmap.index = NONE;
		d->justification = _text_justification_left;
		d->bounds.x1 = port_page.choice + 10;
		d->bounds.y1 = port_page.pitch + 7; /* a line that does not fit is not written at all */
		d->hoffset = port_page.edge;
		d->voffset = small ? 1 : 3;
		if (small) d->font_tag.index = tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME);
		d = port_copy(W_choice + i, match ? PORT_PM "resume_game_button" : PORT_PG "resume_game_button");
		port_label(W_choice + i, T_choice + i, 0);
		d->type = _widget_type_spinner_list;
		d->flags = 1 << _widget_pass_unhandled_events_to_children_bit | 1 << _widget_dpad_leftright_tabs_thru_list_items_bit;
		d->list_flags = 1 << _list_items_generated_from_string_list_tag;
		d->background_bitmap.index = d->list_header_bitmap.index = d->list_footer_bitmap.index = NONE;
		d->justification = _text_justification_center;
		d->bounds.x0 = 3;
		d->bounds.x1 = port_page.choice_w;
		d->bounds.y0 = small ? 1 : 3;
		d->bounds.y1 = port_page.pitch + 7;
		if (small) d->font_tag.index = tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME);
	}
	d = port_copy(W_help, match ? PORT_PM "resume_game_button" : PORT_PG "mission_objective_text");
	port_label(W_help, T_help, 0);
	if (match)
	{
		d->background_bitmap.index = NONE;
		d->justification = _text_justification_left;
		d->hoffset = d->voffset = 0;
		if (small) d->font_tag.index = tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME);
	}
	if (!small) d->font_tag = port_widget[W_label].font_tag;
	d->bounds.x0 = port_page.x + port_page.edge;
	d->bounds.x1 = port_page.x + port_page.w - (kind == PORT_PAUSE_MATCH_QUARTER ? 4 : 16);
	d->bounds.y0 = port_page.y + port_page.help;
	d->bounds.y1 = d->bounds.y0 + 48;
	d->text_color.alpha = d->text_color.red = d->text_color.green = d->text_color.blue = 1.f;

	ask = kind == PORT_PAUSE_ALONE ? "ui\\shell\\error\\confirm_restartlevel_modal_fullscreen" :
		kind == PORT_PAUSE_HALF ? "ui\\shell\\error\\confirm_restartlevel_modal_halfscreen" :
		kind == PORT_PAUSE_MATCH ? "ui\\shell\\error\\error_modal_fullscreen" :
		kind == PORT_PAUSE_MATCH_HALF ? "ui\\shell\\error\\error_modal_halfscreen" : "ui\\shell\\error\\error_modal_qtrscreen";
	d = port_copy(W_ask, ask);
	d->controller_index = _widget_controller_any;
	if (kind == PORT_PAUSE_MATCH) d->background_bitmap = port_widget[W_display].background_bitmap; /* its own is all black */
	index = PORT_LOADED(ask);
	modal = index == NONE ? d : ui_widget_definition_get(index);
	c = modal->child_widget_references.count ? modal->child_widget_references.address : NULL;
	port_add(W_ask, PORT_ID(W_ask_box), c ? c->horizontal_offset : 0, (c ? c->vertical_offset : 0) - (small ? 16 : 0));
	port_on(W_ask, _widget_event_button_a, run, PORT_EVENT_RESTART, NONE);
	port_copy(W_ask_box, match ? "ui\\shell\\error\\error_modal" : "ui\\shell\\error\\confirm_restartlevel")->controller_index = _widget_controller_any;
	port_add(W_ask_box, PORT_ID(W_ask_text), 192, 176);
	if (match)
	{
		port_add(W_ask_box, PORT_LOADED(PORT_MM "a_butn_sm"), 356, 310);
		port_add(W_ask_box, accept, 371, 310);
		port_add(W_ask_box, PORT_LOADED(PORT_MM "b_butn_sm"), 268, 310);
		port_add(W_ask_box, PORT_LOADED(PORT_MM "=cancel_sm"), 284, 310);
		port_copy(W_setup_header, "ui\\shell\\error\\header_error")->string_list_index = 0; /* ATTENTION */
		port_add(W_ask_box, PORT_ID(W_setup_header), 201, 180);
	}
	else
	{
		port_add(W_ask_box, PORT_LOADED("ui\\shell\\error\\confirm_buttons"), 0, 16);
		port_add(W_ask_box, PORT_LOADED("ui\\shell\\error\\header_warning"), 201, 180);
	}
	port_add(W_ask_box, PORT_ID(W_ask_hint), 0, 338);
	port_copy(W_ask_text, match ? "ui\\shell\\error\\error_text_box" : "ui\\shell\\error\\confirm_restartlevel_text_box");
	port_label(W_ask_text, T_ask, match ? 2 : kind);
	port_hint_make();
	if (kind == PORT_PAUSE_MATCH_QUARTER) port_widget[W_ask_hint].string_list_index = 1;
	if (!port_screens_ok) port_log("!display settings in a level: a piece is missing");
	return port_screens_ok;
}
/* before this console starts again in the middle of a match: the others are told, as LEAVE GAME does */
static void port_match_leave(void)
{
	struct network_game_client *client = global_network_game_client_get();
	if (client) network_game_client_leave_game(client);
	dispose_global_network_game_client();
	dispose_global_network_game_server();
	Sleep(300); /* what was said goes out */
}
/* a box as wide and high as wanted, from the pause menu's own: the head of its right half, the foot of its left */
static void port_pause_box(short x, short y, short w, short h, real a)
{
	static char const *const top[3] = { "ui\\shell\\bitmaps\\pausebox_left", "ui\\shell\\bitmaps\\pausebox_center",
		"ui\\shell\\bitmaps\\pausebox_right" },
							 *const foot[3] = { "ui\\shell\\bitmaps\\pausebox2_left", "ui\\shell\\bitmaps\\pausebox2_center",
								 "ui\\shell\\bitmaps\\pausebox2_right" };
	enum { HEAD = 30, FOOT = 34, ALL = 159 };
	char const *const *head = port_page.kind >= PORT_PAUSE_MATCH ? foot : top; /* the levels of matches have only one of the two */
	short i, at = x;
	for (i = 0; i < 3; i++)
	{
		short from = i == 1 ? 4 : 16, to = i == 1 ? w - 32 : 16;
		port_piece(head[i], 0, 0, 0, from, HEAD, at, y, to, HEAD, a);
		port_piece(head[i], 0, 0, 60, from, 40, at, y + HEAD, to, h - HEAD - FOOT, a);
		port_piece(foot[i], 0, 0, ALL - FOOT, from, FOOT, at, y + h - FOOT, to, FOOT, a);
		at += to;
	}
}
/* the arrows beside a choice, as in the main menu, whose picture the levels do not have: dark with a blue edge, bright right after a press */
static void port_pause_arrow(short x, short y, int side, boolean lit, real a)
{
	extern int port_quad_tip;
	rectangle2d r;
	r.x0 = x;
	r.x1 = x + 7;
	r.y0 = y;
	r.y1 = y + 12;
	port_quad_tip = side;
	draw_quad(&r, PIXEL32_FROM_ALPHA(fast_ftol(a * (lit ? 255.f : 170.f))) | (lit ? 0x8accff : 0x3a7cc8));
	if (!lit)
	{
		r.x0 += side < 0 ? 2 : 1;
		r.x1 -= side < 0 ? 1 : 2;
		r.y0 += 2;
		r.y1 -= 2;
		draw_quad(&r, PIXEL32_FROM_ALPHA(fast_ftol(a * 255.f)) | 0x12305c);
	}
	port_quad_tip = 0;
}
static void port_pause_draw(struct widget_instance *widget, point2d offset)
{
	static char const bar[] = "ui\\shell\\bitmaps\\menu_bkds";
	long n = widget->ui_widget_tag_index - PORT_TAG_BASE;
	real a = widget_instance_get_cumulative_alpha_modifier(widget);
	if (n == W_display)
	{
		extern int port_counter_away, port_pictures;
		if (port_page.y < 40 && !render.camera.viewport_bounds.x0 && !render.camera.viewport_bounds.y0) port_counter_away = port_pictures; /* it would cover the title */
		port_pause_box(offset.x + port_page.x, offset.y + port_page.y, port_page.w, port_page.h, a);
	}
	else if (n >= W_row && n < W_row + PORT_PAUSE_ROWS && widget->parent && widget->parent->focused_child == widget)
	{
		short x = offset.x + 8, y = offset.y, h = MAX(port_page.pitch, 18); /* the letters need that much */
		port_piece(bar, 1, 0, 0, 20, 27, x, y, 20, h, a);
		port_piece(bar, 1, 20, 0, 162, 27, x + 20, y, port_page.w - 56, h, a);
		port_piece(bar, 1, 182, 0, 20, 27, x + port_page.w - 36, y, 20, h, a);
	}
	else if (n >= W_choice && n < W_choice + PORT_PAUSE_ROWS)
	{
		short y = offset.y + (port_page.pitch < 20 ? 3 : 7), turned = widget->parameters.list_parameters.last_list_tab_direction;
		port_pause_arrow(offset.x + 3, y, -1, turned < 0, a);
		port_pause_arrow(offset.x + port_page.choice_w - 16, y, 1, turned > 0, a);
	}
}
/* Our menus give their memory back. new_level: every tag is about to be replaced, nothing can lead to them any more. Else in a level, when
   no menu is there and the game goes on: the pause menus get their own lines back first (port_pause_make adds ours at every pause). Never
   in the main menu's own level: its SETTINGS leads to them */
void port_menus_give(boolean new_level)
{
	short i;
	if (port_idle_menus.gone || !(port_opt[O_idle_pages] & IDLE_PAGES_MENUS) || !port_menus_closed()) return;
	if (!new_level)
	{
		if (we_are_at_the_main_menu || port_first_start_holds || game_time_get_paused() ||
			PORT_LOADED(PORT_MM "main_menu_item_settings") != NONE)
			return;
		for (i = 0; i < 3; i++)
		{
			long list = PORT_LOADED(port_pause_lists[i]);
			struct ui_widget_definition *d;
			if (list == NONE || (d = ui_widget_definition_get(list))->child_widget_references.address != port_pause_child[i]) continue;
			d->child_widget_references.address = port_pause_was[i];
			d->child_widget_references.count = port_pause_items[i] - 1;
		}
	}
	port_screens_ok = FALSE;
	memset(port_tag_table, 0, sizeof port_tag_table);
	port_idle_pages_give(&port_idle_menus);
}
/* every picture, in the menus and in play */
void port_menu_sharp_frame(void); /* sharp_pictures_draw.h */
static void port_menu_frame(void)
{
	port_menus_give(FALSE);
	port_setup_frame();
	port_update_frame();
	port_menu_sharp_frame();
	if (!we_are_at_the_main_menu && game_time_get() > 90) port_settings_proven();
}
