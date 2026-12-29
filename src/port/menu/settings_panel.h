/* The display settings in a level: SETTINGS in the pause menu opens the same rows, explanations and question as in the main menu.
   A level's file has none of the main menu's pieces, so the page is made from those of the pause menu, each time the game is paused.
   Included by ui_widget.c after settings_screens.h, whose tables and functions it uses: the two are never there at the same time. */
#define PORT_PG "ui\\shell\\solo_game\\pause_game\\"
enum { PORT_PAUSE_ROWS = 7, PORT_PAUSE_ITEMS = 5 }; /* the intro film is no question in the middle of a game */
static char const *const port_text_pause[] = { "SETTINGS", "DISPLAY SETTINGS", NULL };
static char const *const port_text_pause_ask[] = { "The game must restart.\rCAMPAIGN goes on from\rthe last checkpoint.\rRestart now?",
	"The game must restart.\rThis level starts over.\rRestart now?",
	NULL }; /* a level played by two is never kept, in the original either */
static struct child_widget_reference port_pause_child[2][PORT_PAUSE_ITEMS], *port_pause_was[2];
static struct {
	short y, h, rows, pitch, help;
} port_page; /* where things are, from the top of the player's window */

static void port_pause_make(boolean split)
{
	enum { run = 1 << _event_handler_run_function_bit, open = 1 << _event_handler_open_widget_bit };
	struct ui_widget_definition *d, *modal;
	struct child_widget_reference *c;
	long list, index;
	short i;

	if (!port_idle_pages_take(&port_idle_menus)) return; /* the pause menu is the game's own then, without our line */
	port_screens_ok = TRUE;
	port_refs = port_chars = port_children = port_events = 0;
	port_keep_choices = FALSE;
	if (split)
	{
		port_page.y = 6;
		port_page.h = 228;
		port_page.rows = 25;
		port_page.pitch = 20;
		port_page.help = 167;
	}
	else
	{
		port_page.y = 88;
		port_page.h = 300;
		port_page.rows = 32;
		port_page.pitch = 27;
		port_page.help = 225;
	}
	port_strings(T_items, port_text_pause);
	port_strings(T_labels, port_text_labels);
	port_strings(T_help, port_text_help);
	{ /* two lines of help fit here */
		static char const *const small[] = { "Experimental and slow, often about 15 FPS.\r720P or 480P is better for playing.", NULL };
		port_strings(T_intro, small);
		*(struct unicode_string_list_string_reference *)port_list[T_help - PORT_WIDGETS].string_references.address =
			*(struct unicode_string_list_string_reference *)port_list[T_intro - PORT_WIDGETS].string_references.address;
	}
	port_strings(T_ask, port_text_pause_ask);
	port_strings(T_hint, port_text_hint);
	for (i = 0; i < PORT_PAUSE_ROWS; i++) port_strings(T_choice + i, port_text_choice[i]);

	port_copy(W_display, split ? PORT_PG "pause_game_split_screen" : PORT_PG "pause_game")->controller_index =
		_widget_controller_any; /* who paused; the game's own says the first, and gives the number when it opens it. B goes back when
	                               nothing else is said */
	port_add(W_display, PORT_ID(W_display_list), 0, 0);
	port_add(W_display, PORT_ID(W_display_header), 79, port_page.y + (split ? 2 : 4));
	port_add(W_display, PORT_LOADED(PORT_MM "b_butn_sm"), 87, port_page.y + port_page.h - 25);
	port_add(W_display, PORT_LOADED(PORT_MM "=cancel_sm"), 103, port_page.y + port_page.h - 25);
	port_add(W_display, PORT_LOADED(PORT_MM "a_butn_sm"), 177, port_page.y + port_page.h - 25);
	port_add(W_display, PORT_LOADED(PORT_MM "=accept_sm"), 194, port_page.y + port_page.h - 25);
	port_copy(W_display_header, PORT_PG "mission_objectives_caption");
	port_label(W_display_header, T_items, 1);
	d = port_copy(W_display_list, PORT_PG "pause_list");
	d->flags = 1 << _widget_pass_unhandled_events_to_children_bit | 1 << _widget_dpad_updown_tabs_thru_children_bit;
	d->bounds.x0 = d->bounds.y0 = 0;
	d->bounds.x1 = 640;
	d->bounds.y1 = split ? 240 : 480;
	d->extended_description_widget_tag.index = PORT_ID(W_help);
	port_updates(W_display_list, 1, PORT_INPUT_DISPLAY);
	port_on(W_display_list, _widget_event_created, run, PORT_EVENT_CREATED, NONE);
	port_on(W_display_list, _widget_event_button_a, run, PORT_EVENT_ACCEPT, NONE);
	for (i = 0; i < PORT_PAUSE_ROWS; i++)
		port_add(W_display_list, PORT_ID(W_row + i), 64, port_page.y + port_page.rows + port_page.pitch * i);
	for (i = 0; i < PORT_PAUSE_ROWS; i++)
	{
		d = port_copy(W_row + i, PORT_PG "pause_dialog_bkd");
		d->flags = 1 << _widget_pass_unhandled_events_to_children_bit;
		d->bounds.x1 = 512;
		d->bounds.y1 = port_page.pitch;
		port_add(W_row + i, PORT_ID(W_label + i), 0, 0);
		port_add(W_row + i, PORT_ID(W_choice + i), 290, 0);
		d = port_copy(W_label + i, PORT_PG "resume_game_button");
		port_label(W_label + i, T_labels, i);
		d->background_bitmap.index = NONE;
		d->justification = _text_justification_left;
		d->bounds.x1 = 300;
		d->bounds.y1 = port_page.pitch;
		d->hoffset = 24;
		d->voffset = 3;
		if (split) d->font_tag.index = tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME);
		d = port_copy(W_choice + i, PORT_PG "resume_game_button");
		port_label(W_choice + i, T_choice + i, 0);
		d->type = _widget_type_spinner_list;
		d->flags = 1 << _widget_pass_unhandled_events_to_children_bit | 1 << _widget_dpad_leftright_tabs_thru_list_items_bit;
		d->list_flags = 1 << _list_items_generated_from_string_list_tag;
		d->background_bitmap.index = d->list_header_bitmap.index = d->list_footer_bitmap.index = NONE;
		d->justification = _text_justification_center;
		d->bounds.x0 = 3;
		d->bounds.x1 = 200;
		d->bounds.y0 = 3;
		d->bounds.y1 = port_page.pitch;
		if (split) d->font_tag.index = tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME);
	}
	d = port_copy(W_help, PORT_PG "mission_objective_text");
	port_label(W_help, T_help, 0);
	if (!split) d->font_tag = port_widget[W_label].font_tag;
	d->bounds.x0 = 88;
	d->bounds.x1 = 560;
	d->bounds.y0 = port_page.y + port_page.help;
	d->bounds.y1 = d->bounds.y0 + 48;
	d->text_color.alpha = d->text_color.red = d->text_color.green = d->text_color.blue = 1.f;

	d = port_copy(W_ask,
		split ? "ui\\shell\\error\\confirm_restartlevel_modal_halfscreen" : "ui\\shell\\error\\confirm_restartlevel_modal_fullscreen");
	d->controller_index = _widget_controller_any;
	index = PORT_LOADED(
		split ? "ui\\shell\\error\\confirm_restartlevel_modal_halfscreen" : "ui\\shell\\error\\confirm_restartlevel_modal_fullscreen");
	modal = index == NONE ? d : ui_widget_definition_get(index);
	c = modal->child_widget_references.count ? modal->child_widget_references.address : NULL;
	port_add(W_ask, PORT_ID(W_ask_box), c ? c->horizontal_offset : 0, c ? c->vertical_offset : 0);
	port_on(W_ask, _widget_event_button_a, run, PORT_EVENT_RESTART, NONE);
	port_copy(W_ask_box, "ui\\shell\\error\\confirm_restartlevel");
	port_add(W_ask_box, PORT_ID(W_ask_text), 192, 176);
	port_add(W_ask_box, PORT_LOADED("ui\\shell\\error\\confirm_buttons"), 0, 16);
	port_add(W_ask_box, PORT_LOADED("ui\\shell\\error\\header_warning"), 201, 180);
	port_add(W_ask_box, PORT_ID(W_ask_hint), 0, 338);
	port_copy(W_ask_text, "ui\\shell\\error\\confirm_restartlevel_text_box");
	port_label(W_ask_text, T_ask, split);
	port_hint_make();

	port_copy(W_display_item, PORT_PG "resume_game_button");
	port_label(W_display_item, T_items, 0);
	port_on(W_display_item, _widget_event_button_a, open, 0, PORT_ID(W_display));
	list = PORT_LOADED(split ? PORT_PG "coop_pause_list" : PORT_PG "pause_list");
	if (!port_screens_ok || list == NONE)
	{
		port_log("!pause menu: a piece is missing, left as it was");
		return;
	}
	d = ui_widget_definition_get(list);
	c = port_pause_child[split];
	if (d->child_widget_references.address == c || d->child_widget_references.count != PORT_PAUSE_ITEMS - 1)
		return; /* done since the level was loaded */
	memcpy(c, d->child_widget_references.address, 3 * sizeof *c);
	memcpy(c + 4, (struct child_widget_reference *)d->child_widget_references.address + 3, sizeof *c);
	c[3] = c[0];
	c[3].ui_widget_tag.index = PORT_ID(W_display_item);
	for (i = 0; i < PORT_PAUSE_ITEMS; i++) c[i].vertical_offset = 24 * i - 2; /* five where four were 28 apart */
	port_pause_was[split] = d->child_widget_references.address;
	d->child_widget_references.address = c;
	d->child_widget_references.count = PORT_PAUSE_ITEMS;
}
/* a box as wide and high as wanted, from the pause menu's own: the head of its right half, the foot of its left */
static void port_pause_box(short x, short y, short w, short h, real a)
{
	static char const *const top[3] = { "ui\\shell\\bitmaps\\pausebox_left", "ui\\shell\\bitmaps\\pausebox_center",
		"ui\\shell\\bitmaps\\pausebox_right" },
							 *const foot[3] = { "ui\\shell\\bitmaps\\pausebox2_left", "ui\\shell\\bitmaps\\pausebox2_center",
								 "ui\\shell\\bitmaps\\pausebox2_right" };
	enum { HEAD = 30, FOOT = 34, ALL = 159 };
	short i, at = x;
	for (i = 0; i < 3; i++)
	{
		short from = i == 1 ? 4 : 16, to = i == 1 ? w - 32 : 16;
		port_piece(top[i], 0, 0, 0, from, HEAD, at, y, to, HEAD, a);
		port_piece(top[i], 0, 0, 60, from, 40, at, y + HEAD, to, h - HEAD - FOOT, a);
		port_piece(foot[i], 0, 0, ALL - FOOT, from, FOOT, at, y + h - FOOT, to, FOOT, a);
		at += to;
	}
}
static void port_pause_draw(struct widget_instance *widget, point2d offset)
{
	static char const bar[] = "ui\\shell\\bitmaps\\menu_bkds";
	long n = widget->ui_widget_tag_index - PORT_TAG_BASE;
	real a = widget_instance_get_cumulative_alpha_modifier(widget);
	if (n == W_display)
		port_pause_box(offset.x + 64, offset.y + port_page.y, 512, port_page.h, a);
	else if (n >= W_row && n < W_row + PORT_PAUSE_ROWS && widget->parent && widget->parent->focused_child == widget)
	{
		short x = offset.x + 8, y = offset.y, h = port_page.pitch;
		port_piece(bar, 1, 0, 0, 20, 27, x, y, 20, h, a);
		port_piece(bar, 1, 20, 0, 162, 27, x + 20, y, 456, h, a);
		port_piece(bar, 1, 182, 0, 20, 27, x + 476, y, 20, h, a);
	}
}
static boolean port_menus_closed(void)
{
	short i;
	for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		if (widget_globals.active_widgets[i] || widget_globals.widget_stack[i]) return FALSE;
	return TRUE;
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
		for (i = 0; i < 2; i++)
		{
			long list = PORT_LOADED(i ? PORT_PG "coop_pause_list" : PORT_PG "pause_list");
			struct ui_widget_definition *d;
			if (list == NONE || (d = ui_widget_definition_get(list))->child_widget_references.address != port_pause_child[i]) continue;
			d->child_widget_references.address = port_pause_was[i];
			d->child_widget_references.count = PORT_PAUSE_ITEMS - 1;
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
