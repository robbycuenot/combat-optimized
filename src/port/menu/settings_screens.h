/* SETTINGS on the main menu: a choice of player profiles, display settings or ABOUT, and the last two screens themselves.
   Made in memory from copies of the game's own screens each time the main menu loads; the map is not changed on the disk.
   Copies are known by tag numbers of our own (port_tag in ui_widget_group.h). Included by ui_widget.c. */
#include "port/system/version.h"
#include "port/update/update.h"
#include "port/memory/idle_pages.h"
#define PORT_MM "ui\\shell\\main_menu\\"
#define PORT_MP PORT_MM "multiplayer_type_select\\"
#define PORT_PE PORT_MM "settings_select\\player_setup\\player_profile_edit\\"
enum {
	PORT_ROWS = 9,
	PORT_EVENT_CREATED = 200,
	PORT_EVENT_ACCEPT,
	PORT_EVENT_RESTART,
	PORT_EVENT_PANEL,
	PORT_EVENT_SETUP_CREATED,
	PORT_EVENT_SETUP_START,
	PORT_EVENT_NOTHING,
	PORT_EVENT_STOP,
	PORT_EVENT_UPDATE,
	PORT_EVENT_UPDATE_GO,
	PORT_EVENT_UPDATE_BACK,
	PORT_EVENT_REPORT,
	PORT_EVENT_REPORT_GO,
	PORT_EVENT_NOTES_UP,
	PORT_EVENT_NOTES_DOWN,
	PORT_EVENT_NEW_PROFILE,
	PORT_EVENT_NEW_CAMPAIGN,
	PORT_EVENT_UNLOCK_GO,
	PORT_INPUT_SETTINGS = 200,
	PORT_INPUT_DISPLAY,
	PORT_INPUT_SETUP
};
enum { PORT_SETUP_ROWS = 4 }; /* three resolutions and the intro film */
enum {
	W_settings,
	W_settings_header,
	W_settings_list,
	W_profiles_item,
	W_display_item,
	W_about,
	W_about_picture,
	W_about_text,
	W_version_item,
	W_version,
	W_version_header,
	W_version_name,
	W_version_text,
	W_update_item,
	W_update,
	W_update_header,
	W_update_text,
	W_update_list,
	W_update_row,
	W_update_label,
	W_update_choice,
	W_report_item,
	W_report,
	W_report_header,
	W_report_text,
	W_report_list,
	W_report_row,
	W_report_label,
	W_report_choice,
	W_unlock,
	W_unlock_header,
	W_unlock_text,
	W_unlock_list,
	W_unlock_row,
	W_unlock_label,
	W_unlock_choice,
	W_display,
	W_display_header,
	W_display_list,
	W_help,
	W_ask,
	W_ask_box,
	W_ask_text,
	W_ask_hint,
	W_row,
	W_label = W_row + PORT_ROWS,
	W_choice = W_label + PORT_ROWS,
	W_setup = W_choice + PORT_ROWS,
	W_setup_header,
	W_setup_list,
	W_intro,
	W_setup_help,
	W_work,
	W_work_header,
	W_work_text,
	W_size,
	W_size_label = W_size + PORT_SETUP_ROWS,
	W_size_choice = W_size_label + PORT_SETUP_ROWS,
	PORT_WIDGETS = W_size_choice + PORT_SETUP_ROWS,
	T_items = PORT_WIDGETS,
	T_about,
	T_labels,
	T_help,
	T_ask,
	T_hint,
	T_intro,
	T_sizes,
	T_size_help,
	T_yes,
	T_work,
	T_version,
	T_update,
	T_update_label,
	T_versions,
	T_report,
	T_report_label,
	T_problems,
	T_unlock,
	T_unlock_label,
	T_unlock_choice,
	T_choice,
	PORT_TAGS_USED = T_choice + PORT_ROWS
};
#define PORT_ID(n) (PORT_TAG_BASE + (n))
_Static_assert(PORT_TAGS_USED <= PORT_TAGS, "PORT_TAGS in text.patch");
void *port_tag_table[PORT_TAGS];
/* only used while one of our menus can open: in whole pages of their own, which are given back in between (port/memory/idle_pages.h) */
static struct __declspec(align(4096)) {
	struct ui_widget_definition widget[PORT_WIDGETS];
	struct unicode_string_list_group_header list[PORT_TAGS_USED - PORT_WIDGETS];
	struct unicode_string_list_string_reference ref[160];
	wchar_t text[6800];
	struct child_widget_reference child[136];
	struct event_handler_reference event[60];
	struct game_data_input_reference input[3];
	struct port_note { /* a piece of the release notes: letters of one kind on one line, or something drawn */
		short at, letters, x, y, w;
		unsigned char look, style;
	} note[520];
} port_menus;
struct idle_pages port_idle_menus = { &port_menus, sizeof port_menus };
#define port_widget port_menus.widget
#define port_list port_menus.list
#define port_ref port_menus.ref
#define port_text port_menus.text
#define port_child port_menus.child
#define port_handler port_menus.event
#define port_input port_menus.input
static short port_refs, port_chars, port_children, port_events;
static boolean port_screens_ok;
static short port_choice[PORT_ROWS];
static boolean port_keep_choices;
static short port_update_at; /* the version chosen on the update page */
static short port_notes_top; /* how far its notes are scrolled */
static boolean port_report_wanted; /* the player sends the report: its work begins when that of the last time has ended */
static boolean port_update_wanted; /* the update page is open and its work not begun: that of the last time may still be ending */
static float port_crop_x, port_crop_y;

static char const *const port_text_items[] = { "PLAYER PROFILES", "DISPLAY SETTINGS", "UPDATE", "REPORT A PROBLEM", "ABOUT", NULL };
static char const *const port_text_about[] = { "Change the name, controls and\rcolor of a player profile.",
	"Set the resolution, frame rate\rand other picture options.", "Check for updates from\rcombat-optimized.cuenot.io.", "Did something go wrong?\rSend the game's logs.", "Version information and credits.", NULL };
#ifdef PORT_PLAYER
#define PORT_VERSION_KIND ""
#else
#define PORT_VERSION_KIND " TEST"
#endif
/* room for the longest text of the update page, which is written each time it changes */
static char const *const port_text_update[] = { "                                                                                                                                                                                                       ", NULL };
#define PORT_SPACES "                                                                                "
static char const *const port_text_report[] = { PORT_SPACES PORT_SPACES PORT_SPACES PORT_SPACES PORT_SPACES, NULL }; /* written each time it changes */
static char const *const port_text_report_label[] = { "PROBLEM:", NULL };
static char const *const port_text_problems[] = { "FROZE", "CRASHED", "NO PICTURE", "SLOW", "GRAPHICS", "SOUND", "CONTROLS", "UPDATE", "OTHER", NULL };
static char const *const port_problems[] = { "froze", "crashed", "no_picture", "slow", "graphics", "sound", "controls", "update", "other" }; /* the same for the server */
static char const *const port_text_unlock[] = {
	"NO: levels open one after another,\ras in the original game.\r \rYES: every level is open from the start,\ron all four difficulties.", NULL };
static char const *const port_text_unlock_label[] = { "UNLOCK ALL LEVELS:", NULL };
static char const *const port_text_unlock_choice[] = { "NO", "YES", NULL };
static char const *const port_text_update_label[] = { "VERSION:", NULL };
#define PORT_FOUR(x) x, x, x, x
static char const *const port_text_versions[] = { PORT_FOUR(PORT_FOUR("                       ")), "                       ", NULL }; /* written when they are known */
static char const *const port_text_version[] = { "COMBAT-OPTIMIZED",
	"Version " PORT_VERSION PORT_VERSION_KIND
	"\rMade from Halo 01.10.12.2276\rcombat-optimized.cuenot.io\r \rAn unofficial project, not affiliated with\rMicrosoft, Bungie or Halo Studios.\r \rBuilt on the decompilation by punpckhdq and others.\rInspired by Grimdoomer's HD patch for Halo 2."
	"\rStellar display modes by MakeMHz / LoveMHz.",
	NULL };
static char const *const port_text_labels[] = {
	"RESOLUTION:", "SHAPE:", "FRAME COUNTER:", "TARGET FRAME RATE:", "DETAIL:", "SMOKE:", "GRAPHICS CHIP:", "FIELD OF VIEW:", "ENHANCED INTRO:", NULL
};
#define PORT_IS_1080(choice) ((choice) == 0)
enum { PORT_SIZES = 4 };
/* the same words in the settings and in the setup */
#define PORT_TEXT_720 "Note: lock to 30FPS for\rthe most consistent gameplay experience."
#define PORT_TEXT_540 "Perfect integer scaling for 1080p / 4K TVs."
#define PORT_TEXT_480 "The recommended setting for\rconsistent 60FPS gameplay."
#define PORT_TEXT_FOV "Shows more to the sides, all of it smaller.\rScopes and cutscenes stay as they were."
#define PORT_TEXT_FOV_LESS "Shows less to the sides, all of it larger.\rScopes and cutscenes stay as they were."
#define PORT_TEXT_FILM \
	"The film before the menu, as it always was.", \
		"Frame-interpolated and upscaled\rintro video.",
static char const *const port_text_help[] = {
	"Experimental. For Stellar, with Force 1080p30 on.\rOften about 15 FPS, and busy scenes run in\rslow motion. 720P or 480P is better for playing.",
	PORT_TEXT_720,
	PORT_TEXT_540, PORT_TEXT_480, "Widescreen.",
	"Widescreen output resolution with\r4:3 internal rendering and pillarboxing.",
	"Direct 4:3 output. May require display\radjustment on modern TVs to prevent stretching.", "No frame counter.",
	"Shows frames per second\rin the corner of the screen.",
	"Even, but slow to answer the controls.", "Steadier than 30 where 30 cannot be held.\rSlower to answer the controls.",
	"Original game frame rate.\rRecommended for higher resolutions.", "Smoother. Can dip in big fights.",
	"Always full detail.\rCan slow down in big fights.", "Full detail, but coarser for a moment\rwhen it would miss the target frame rate.",
	"Coarser shading all the time.\rThe steadiest frame rate.", "All of the smoke.", "Thinner smoke. Faster in big fights.",
	"The original speed.", "Overclocked GPU. Thermal paste\rreplacement recommended before use.",
	PORT_TEXT_FOV_LESS, PORT_TEXT_FOV_LESS, "The original field of view.", PORT_TEXT_FOV, PORT_TEXT_FOV, PORT_TEXT_FOV,
	PORT_TEXT_FILM "The most 1080p allows.\rDrops to 15 when a picture is late.", NULL
};
static char const *const port_text_ask[] = { "The game must restart\rto make this change.\rRestart now?", NULL };
static char const *const port_text_hint[] = {
	"No picture after that? Hold BACK and press the right stick in\rfor 5 seconds to reset these settings.",
	"No picture? Hold BACK and the\rright stick in for 5 seconds.", NULL
};
static char const *const port_text_choice[PORT_ROWS][7] = { { "1080P", "720P", "540P", "480P", NULL },
	{ "16:9", "4:3 BARS", "4:3 DIRECT", NULL }, { "OFF", "ON", NULL }, { "15 FPS", "20 FPS", "30 FPS", "60 FPS", NULL }, { "FULL", "DYNAMIC", "REDUCED", NULL },
	{ "FULL", "LIGHT", NULL }, { "233 MHZ", "266 MHZ", NULL }, { "50", "60", "70", "80", "90", "100", NULL }, { "OFF", "ON", NULL } };

/* ---- the setup before the first menu, port/menu/first_start.c */
extern int port_first_start_holds;
extern int volatile port_first_start_state, port_first_start_done, port_first_start_size;
int port_first_start_have(int size);
void port_first_start_start(int mask, unsigned char const *dxt);
extern int port_first_start_film;
int port_first_start_film_done(int *left, int *picture), port_first_start_direct(void), port_film_needs(int again);
void port_film_again(void);
void port_first_start_stop(void), port_first_start_end(void);
int snprintf(char *, unsigned, char const *, ...);
static char const *const port_text_intro[] = {
	"Static assets are redrawn from your own game files.\rThis happens once and takes about\rone minute for each resolution you select.",
	NULL
};
static char const *const port_text_sizes[] = { "480P:", "540P:", "720P:", "ENHANCED INTRO:", NULL };
static char const *const port_text_yes[] = { "YES", "NO", NULL };
static char const *const port_text_size_help[] = { PORT_TEXT_480, PORT_TEXT_540, PORT_TEXT_720,
	"Your resolution now, so it is always made.\rPress A to start.\rWidescreen: SETTINGS, DISPLAY SETTINGS.", PORT_TEXT_FILM NULL };
static char const *const port_text_work[] = { "Drawing the menu's logo for 480p.\rPlease leave the console on.",
	"Drawing the menu's logo for 540p.\rPlease leave the console on.", "Drawing the menu's logo for 720p.\rPlease leave the console on.",
	"The pictures could not be saved: is the hard drive full?\rThe game goes on with its original pictures.",
	"There was not enough memory.\rThe game goes on with its original pictures.",
	"This is another version of the intro film than\rthe one this was made for. The original stays.",
	"                                                                                                                                ",
	NULL };
static short const port_setup_sizes[3] = { 1, 2, 0 }; /* the rows, as numbers of the setting */

/* the rows are the settings in their order; only the sizes are listed from large to small: 1080, 720, 540, 480 */
enum { PORT_ROW_FOV = 7, PORT_ROW_FILM = 8 }; /* the first is the only row whose setting has another number */
enum { PORT_VIEWS = 6, PORT_VIEW_FIRST = 4 }; /* in the file 70 is 0, up to 100, then 50 and 60; the list starts with 50 */
static short const port_sizes[PORT_SIZES] = { 3, 0, 2, 1 };
static short const port_rates[4] = { 3, 2, 0, 1 }; /* 15, 20, 30, 60: the file had 0 for 30 and 1 for 60 before there were more */
static short port_choice_get(short row)
{
	short i;
	if (row == S_smooth)
	{
		for (i = 0; i < 3 && port_rates[i] != port_set[S_smooth]; i++);
		return i;
	}
	if (row == PORT_ROW_FOV) return (port_set[S_fov] + PORT_VIEWS - PORT_VIEW_FIRST) % PORT_VIEWS;
	if (row) return port_set[row];
	for (i = 0; i < PORT_SIZES - 1 && port_sizes[i] != port_set[S_size]; i++);
	return i;
}
static void port_choice_set(short row, short value) 
{
	if (row == PORT_ROW_FOV)
		port_set[S_fov] = (value + PORT_VIEW_FIRST) % PORT_VIEWS;
	else
		port_set[row] = row == S_smooth ? port_rates[value & 3] : row ? value : port_sizes[value];
}
static struct ui_widget_definition *port_copy(short n, char const *name)
{
	long index = tag_loaded(UI_WIDGET_DEFINITION_TAG, name);
	struct ui_widget_definition *d = &port_widget[n];
	if (index == NONE)
	{
		port_screens_ok = FALSE;
		memset(d, 0, sizeof *d);
		d->background_bitmap.index = d->text_label_unicode_string_list_tag.index = NONE;
	}
	else
		*d = *ui_widget_definition_get(index);
	d->event_handler_references.count = d->child_widget_references.count = d->game_data_input_references.count =
		d->conditional_widget_references.count = 0;
	d->extended_description_widget_tag.index = NONE;
	port_tag_table[n] = d;
	return d;
}
static void port_strings(short t, char const *const *text)
{
	struct unicode_string_list_group_header *list = &port_list[t - PORT_WIDGETS];
	short i, k;
	list->string_references.address = &port_ref[port_refs];
	for (i = 0; text[i]; i++)
	{
		struct unicode_string_list_string_reference *r = &port_ref[port_refs++];
		r->string.address = &port_text[port_chars];
		for (k = 0; text[i][k]; k++) port_text[port_chars++] = text[i][k];
		port_text[port_chars++] = 0;
		r->string.size = (k + 1) * sizeof(wchar_t);
	}
	list->string_references.count = i;
	port_tag_table[t] = list;
}
static void port_add(short parent, long child, short x, short y)
{
	struct ui_widget_definition *d = &port_widget[parent];
	struct child_widget_reference *c = &port_child[port_children++];
	if (child == NONE) port_screens_ok = FALSE;
	if (!d->child_widget_references.count++) d->child_widget_references.address = c;
	memset(c, 0, sizeof *c);
	c->ui_widget_tag.index = child;
	c->horizontal_offset = x;
	c->vertical_offset = y;
}
static void port_on(short n, short type, unsigned long flags, short function, long open)
{
	struct ui_widget_definition *d = &port_widget[n];
	struct event_handler_reference *e = &port_handler[port_events++];
	if (!d->event_handler_references.count++) d->event_handler_references.address = e;
	memset(e, 0, sizeof *e);
	e->flags = flags;
	e->event_type = type;
	e->function = function;
	e->ui_widget_tag.index = open;
	e->sound_effect_tag.index = NONE;
}
static void port_label(short n, short list, short string)
{
	port_widget[n].text_label_unicode_string_list_tag.index = PORT_ID(list);
	port_widget[n].string_list_index = string;
}
static void port_updates(short n, short slot, short function)
{
	port_input[slot].function = function;
	port_widget[n].game_data_input_references.count = 1;
	port_widget[n].game_data_input_references.address = &port_input[slot];
}
static void port_hint_make(void) /* below the question */
{
	struct ui_widget_definition *d = port_copy(W_ask_hint, PORT_MM "=cancel_sm");
	port_label(W_ask_hint, T_hint, 0);
	d->bounds.x0 = 60;
	d->bounds.x1 = 580;
	d->bounds.y0 = 0;
	d->bounds.y1 = 44;
	d->justification = _text_justification_center;
}
#define PORT_LOADED(name) tag_loaded(UI_WIDGET_DEFINITION_TAG, name)
/* before the main menu opens */
static void port_unlock_make(void);
static void port_screens_make(void)
{
	enum { run = 1 << _event_handler_run_function_bit, open = 1 << _event_handler_open_widget_bit };
	long item = PORT_LOADED(PORT_MM "main_menu_item_settings"),
		 profiles = PORT_LOADED(PORT_MM "settings_select\\player_setup\\player_profile_select_screen");
	short i;

	/* without memory the menu stays as it was */
	if (!port_idle_pages_take(&port_idle_menus))
	{
		port_screens_ok = FALSE;
		return;
	}
	port_screens_ok = item != NONE && profiles != NONE;
	port_refs = port_chars = port_children = port_events = 0;
	port_keep_choices = FALSE;
	port_strings(T_items, port_text_items);
	port_strings(T_about, port_text_about);
	port_strings(T_labels, port_text_labels);
	port_strings(T_help, port_text_help);
	port_strings(T_ask, port_text_ask);
	for (i = 0; i < PORT_ROWS; i++) port_strings(T_choice + i, port_text_choice[i]);

	/* children of one parent must be added together */
	port_copy(W_settings, PORT_MP "multiplayer_type_select_screen");
	port_add(W_settings, PORT_ID(W_settings_header), 0, 0);
	port_add(W_settings, PORT_ID(W_settings_list), 0, 0);
	port_add(W_settings, PORT_LOADED(PORT_MM "button_key"), 0, 0);
	port_copy(W_settings_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_settings_list, PORT_MP "multiplayer_type_select_list")->extended_description_widget_tag.index = PORT_ID(W_about);
	port_add(W_settings_list, PORT_ID(W_profiles_item), 0, -33);
	port_add(W_settings_list, PORT_ID(W_display_item), 0, -33);
	port_add(W_settings_list, PORT_ID(W_update_item), 0, -33);
	port_add(W_settings_list, PORT_ID(W_report_item), 0, 0);
	port_add(W_settings_list, PORT_ID(W_version_item), 0, 33);
	port_updates(W_settings_list, 0, PORT_INPUT_SETTINGS);
	port_copy(W_profiles_item, PORT_MP "multiplayer_type_coop_item");
	port_label(W_profiles_item, T_items, 0);
	port_on(W_profiles_item, _widget_event_button_a, open, 0, profiles);
	port_on(W_profiles_item, _widget_event_button_start, open, 0, profiles);
	port_copy(W_display_item, PORT_MP "multiplayer_type_split_item");
	port_label(W_display_item, T_items, 1);
	port_on(W_display_item, _widget_event_button_a, open, 0, PORT_ID(W_display));
	port_on(W_display_item, _widget_event_button_start, open, 0, PORT_ID(W_display));
	port_copy(W_update_item, PORT_MP "multiplayer_type_conn_item");
	port_label(W_update_item, T_items, 2);
	port_on(W_update_item, _widget_event_button_a, open, 0, PORT_ID(W_update));
	port_on(W_update_item, _widget_event_button_start, open, 0, PORT_ID(W_update));
	port_copy(W_report_item, PORT_MP "multiplayer_type_conn_item");
	port_label(W_report_item, T_items, 3);
	port_on(W_report_item, _widget_event_button_a, open, 0, PORT_ID(W_report));
	port_on(W_report_item, _widget_event_button_start, open, 0, PORT_ID(W_report));
	port_copy(W_version_item, PORT_MP "multiplayer_type_conn_item");
	port_label(W_version_item, T_items, 4);
	port_on(W_version_item, _widget_event_button_a, open, 0, PORT_ID(W_version));
	port_on(W_version_item, _widget_event_button_start, open, 0, PORT_ID(W_version));
	port_copy(W_about, PORT_MP "multiplayer_type_list_ext_desc");
	port_add(W_about, PORT_ID(W_about_picture), 0, 0);
	port_add(W_about, PORT_ID(W_about_text), 0, 37);
	port_copy(W_about_picture, PORT_MP "multiplayer_options_pic");
	port_copy(W_about_text, PORT_MP "multiplayer_options_txt");
	port_label(W_about_text, T_about, 0);

	port_strings(T_update, port_text_update);
	port_copy(W_update, PORT_PE "advanced_controls\\advanced_controls_screen");
	port_add(W_update, PORT_ID(W_update_list), 0, 0);
	port_add(W_update, PORT_ID(W_update_header), 0, 0);
	port_add(W_update, PORT_ID(W_update_text), 0, -160);
	port_on(W_update, _widget_event_created, run, PORT_EVENT_UPDATE, NONE);
	port_on(W_update, _widget_event_button_b, run, PORT_EVENT_UPDATE_BACK, NONE);
	port_on(W_update, _widget_event_button_back, run, PORT_EVENT_UPDATE_BACK, NONE);
	port_copy(W_update_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_update_text, PORT_PE "advanced_controls\\advanced_controls_help");
	port_label(W_update_text, T_update, 0);
	port_strings(T_update_label, port_text_update_label);
	port_strings(T_versions, port_text_versions);
	port_copy(W_update_list, PORT_PE "advanced_controls\\advanced_controls_menu");
	port_on(W_update_list, _widget_event_button_a, run, PORT_EVENT_UPDATE_GO, NONE);
	port_on(W_update_list, _widget_event_button_start, run, PORT_EVENT_UPDATE_GO, NONE);
	port_on(W_update_list, _widget_event_button_dpad_up, run, PORT_EVENT_NOTES_UP, NONE);
	port_on(W_update_list, _widget_event_button_dpad_down, run, PORT_EVENT_NOTES_DOWN, NONE);
	port_on(W_update_list, _widget_event_left_analog_stick_up, run, PORT_EVENT_NOTES_UP, NONE);
	port_on(W_update_list, _widget_event_left_analog_stick_down, run, PORT_EVENT_NOTES_DOWN, NONE);
	port_on(W_update_list, _widget_event_right_analog_stick_up, run, PORT_EVENT_NOTES_UP, NONE);
	port_on(W_update_list, _widget_event_right_analog_stick_down, run, PORT_EVENT_NOTES_DOWN, NONE);
	port_add(W_update_list, PORT_ID(W_update_row), 54, 102);
	port_copy(W_update_row, PORT_PE "controller_edit\\op_joystick_config");
	port_add(W_update_row, PORT_ID(W_update_label), 0, 0);
	port_add(W_update_row, PORT_ID(W_update_choice), 290, 1);
	port_copy(W_update_label, PORT_PE "controller_edit\\joystick_config_label");
	port_label(W_update_label, T_update_label, 0);
	port_copy(W_update_choice, PORT_PE "controller_edit\\joystick_config_spinner");
	port_label(W_update_choice, T_versions, 0);
	port_strings(T_report, port_text_report);
	port_strings(T_report_label, port_text_report_label);
	port_strings(T_problems, port_text_problems);
	port_copy(W_report, PORT_PE "advanced_controls\\advanced_controls_screen");
	port_add(W_report, PORT_ID(W_report_list), 0, 0);
	port_add(W_report, PORT_ID(W_report_header), 0, 0);
	port_add(W_report, PORT_ID(W_report_text), 0, -160);
	port_on(W_report, _widget_event_created, run, PORT_EVENT_REPORT, NONE);
	port_on(W_report, _widget_event_button_b, run, PORT_EVENT_UPDATE_BACK, NONE);
	port_on(W_report, _widget_event_button_back, run, PORT_EVENT_UPDATE_BACK, NONE);
	port_copy(W_report_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_report_text, PORT_PE "advanced_controls\\advanced_controls_help")->bounds.y1 += 120;
	port_label(W_report_text, T_report, 0);
	port_copy(W_report_list, PORT_PE "advanced_controls\\advanced_controls_menu");
	port_on(W_report_list, _widget_event_button_a, run, PORT_EVENT_REPORT_GO, NONE);
	port_on(W_report_list, _widget_event_button_start, run, PORT_EVENT_REPORT_GO, NONE);
	port_add(W_report_list, PORT_ID(W_report_row), 54, 102);
	port_copy(W_report_row, PORT_PE "controller_edit\\op_joystick_config");
	port_add(W_report_row, PORT_ID(W_report_label), 0, 0);
	port_add(W_report_row, PORT_ID(W_report_choice), 290, 1);
	port_copy(W_report_label, PORT_PE "controller_edit\\joystick_config_label");
	port_label(W_report_label, T_report_label, 0);
	port_copy(W_report_choice, PORT_PE "controller_edit\\joystick_config_spinner");
	port_label(W_report_choice, T_problems, 0);
	port_strings(T_unlock, port_text_unlock);
	port_strings(T_unlock_label, port_text_unlock_label);
	port_strings(T_unlock_choice, port_text_unlock_choice);
	port_copy(W_unlock, PORT_PE "advanced_controls\\advanced_controls_screen")->flags |= 1 << _widget_dont_push_history_data_bit;
	port_add(W_unlock, PORT_ID(W_unlock_list), 0, 0);
	port_add(W_unlock, PORT_ID(W_unlock_header), 0, 0);
	port_add(W_unlock, PORT_ID(W_unlock_text), 0, -160);
	port_add(W_unlock, PORT_LOADED(PORT_MM "b_butn"), 374, 414);
	port_add(W_unlock, PORT_LOADED(PORT_MM "=back"), 395, 414);
	port_add(W_unlock, PORT_LOADED(PORT_MM "a_butn"), 471, 414);
	port_add(W_unlock, PORT_LOADED(PORT_MM "=accept"), 492, 414);
	port_on(W_unlock, _widget_event_button_b, 1 << _event_handler_go_back_to_previous_widget_bit, 0, NONE);
	port_on(W_unlock, _widget_event_button_back, 1 << _event_handler_go_back_to_previous_widget_bit, 0, NONE);
	port_copy(W_unlock_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_unlock_text, PORT_PE "advanced_controls\\advanced_controls_help")->bounds.y1 += 60;
	port_label(W_unlock_text, T_unlock, 0);
	port_copy(W_unlock_list, PORT_PE "advanced_controls\\advanced_controls_menu");
	port_on(W_unlock_list, _widget_event_button_a, run | open, PORT_EVENT_UNLOCK_GO, NONE);
	port_on(W_unlock_list, _widget_event_button_start, run | open, PORT_EVENT_UNLOCK_GO, NONE);
	port_add(W_unlock_list, PORT_ID(W_unlock_row), 54, 102);
	port_copy(W_unlock_row, PORT_PE "controller_edit\\op_joystick_config");
	port_add(W_unlock_row, PORT_ID(W_unlock_label), 0, 0);
	port_add(W_unlock_row, PORT_ID(W_unlock_choice), 290, 1);
	port_copy(W_unlock_label, PORT_PE "controller_edit\\joystick_config_label");
	port_label(W_unlock_label, T_unlock_label, 0);
	port_copy(W_unlock_choice, PORT_PE "controller_edit\\joystick_config_spinner");
	port_label(W_unlock_choice, T_unlock_choice, 0);
	port_strings(T_version, port_text_version);
	port_copy(W_version, PORT_PE "advanced_controls\\advanced_controls_screen");
	port_add(W_version, PORT_ID(W_version_header), 0, 0);
	port_add(W_version, PORT_ID(W_version_name), 56, 98);
	port_add(W_version, PORT_ID(W_version_text), 0, -185);
	port_add(W_version, PORT_LOADED(PORT_MM "b_butn"), 480, 414);
	port_add(W_version, PORT_LOADED(PORT_MM "=back"), 501, 414);
	port_copy(W_version_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_version_name, PORT_PE "controller_edit\\joystick_config_label");
	port_label(W_version_name, T_version, 0);
	port_copy(W_version_text, PORT_PE "advanced_controls\\advanced_controls_help")->bounds.y1 += 170;
	port_label(W_version_text, T_version, 1);

	port_copy(W_display, PORT_PE "advanced_controls\\advanced_controls_screen");
	port_add(W_display, PORT_ID(W_display_list), 0, 0);
	port_add(W_display, PORT_ID(W_display_header), 0, 0);
	port_add(W_display, PORT_LOADED(PORT_MM "button_key_options"), 0, 0);
	port_copy(W_display_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_display_list, PORT_PE "advanced_controls\\advanced_controls_menu")->extended_description_widget_tag.index = PORT_ID(W_help);
	port_updates(W_display_list, 1, PORT_INPUT_DISPLAY);
	port_on(W_display_list, _widget_event_created, run, PORT_EVENT_CREATED, NONE);
	port_on(W_display_list, _widget_event_button_a, run, PORT_EVENT_ACCEPT, NONE);
	port_on(W_display_list, _widget_event_button_start, run, PORT_EVENT_ACCEPT, NONE);
	for (i = 0; i < PORT_ROWS; i++) port_add(W_display_list, PORT_ID(W_row + i), 54, 74 + 25 * i);
	for (i = 0; i < PORT_ROWS; i++)
	{
		port_copy(W_row + i, PORT_PE "controller_edit\\op_joystick_config");
		port_add(W_row + i, PORT_ID(W_label + i), 0, 0);
		port_add(W_row + i, PORT_ID(W_choice + i), 290, 1);
		port_copy(W_label + i, PORT_PE "controller_edit\\joystick_config_label");
		port_label(W_label + i, T_labels, i);
		port_copy(W_choice + i, PORT_PE "controller_edit\\joystick_config_spinner");
		port_label(W_choice + i, T_choice + i, 0);
	}
	port_copy(W_help, PORT_PE "advanced_controls\\advanced_controls_help");
	port_label(W_help, T_help, 0);

	port_copy(W_ask, PORT_MM "player_profiles_select\\empty_profile_selected_text");
	port_add(W_ask, PORT_ID(W_ask_box), 0, 0);
	port_on(W_ask, _widget_event_button_a, run, PORT_EVENT_RESTART, NONE);
	port_on(W_ask, _widget_event_button_start, run, PORT_EVENT_RESTART, NONE);
	port_copy(W_ask_box, "ui\\shell\\error\\confirm_empty_profile");
	port_add(W_ask_box, PORT_ID(W_ask_text), 192, 176);
	port_add(W_ask_box, PORT_LOADED("ui\\shell\\error\\confirm_buttons"), 0, 16);
	port_add(W_ask_box, PORT_LOADED("ui\\shell\\error\\header_attention"), 201, 180);
	port_add(W_ask_box, PORT_ID(W_ask_hint), 0, 338);
	port_copy(W_ask_text, "ui\\shell\\error\\confirm_empty_player_text_box");
	port_label(W_ask_text, T_ask, 0);
	port_strings(T_hint, port_text_hint);
	port_hint_make();

	port_strings(T_intro, port_text_intro);
	port_strings(T_sizes, port_text_sizes);
	port_strings(T_size_help, port_text_size_help);
	port_strings(T_yes, port_text_yes);
	port_strings(T_work, port_text_work);
	port_copy(W_setup, PORT_PE "advanced_controls\\advanced_controls_screen");
	port_add(W_setup, PORT_ID(W_setup_list), 0, 0);
	port_add(W_setup, PORT_ID(W_setup_header), 0, 0);
	port_add(W_setup, PORT_ID(W_intro), 0, -243);
	port_add(W_setup, PORT_LOADED(PORT_MM "a_butn"), 471, 414);
	port_add(W_setup, PORT_LOADED(PORT_MM "=accept"), 492, 414);
	port_on(W_setup, _widget_event_button_b, run, PORT_EVENT_NOTHING, NONE);
	port_on(W_setup, _widget_event_button_back, run, PORT_EVENT_NOTHING, NONE);
	port_copy(W_setup_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_intro, PORT_PE "advanced_controls\\advanced_controls_help");
	port_label(W_intro, T_intro, 0);
	port_copy(W_setup_list, PORT_PE "advanced_controls\\advanced_controls_menu")->extended_description_widget_tag.index =
		PORT_ID(W_setup_help);
	port_updates(W_setup_list, 2, PORT_INPUT_SETUP);
	port_on(W_setup_list, _widget_event_created, run, PORT_EVENT_SETUP_CREATED, NONE);
	port_on(W_setup_list, _widget_event_button_a, run, PORT_EVENT_SETUP_START, NONE);
	port_on(W_setup_list, _widget_event_button_start, run, PORT_EVENT_SETUP_START, NONE);
	port_on(W_setup_list, _widget_event_button_b, run, PORT_EVENT_NOTHING, NONE);
	port_on(W_setup_list, _widget_event_button_back, run, PORT_EVENT_NOTHING, NONE); /* there is nothing to go back to */
	for (i = 0; i < PORT_SETUP_ROWS; i++) port_add(W_setup_list, PORT_ID(W_size + i), 54, 162 + 30 * i);
	for (i = 0; i < PORT_SETUP_ROWS; i++)
	{
		port_copy(W_size + i, PORT_PE "controller_edit\\op_joystick_config");
		port_add(W_size + i, PORT_ID(W_size_label + i), 0, 0);
		port_add(W_size + i, PORT_ID(W_size_choice + i), 290, 1);
		port_copy(W_size_label + i, PORT_PE "controller_edit\\joystick_config_label");
		port_label(W_size_label + i, T_sizes, i);
		port_copy(W_size_choice + i, PORT_PE "controller_edit\\joystick_config_spinner");
		port_label(W_size_choice + i, i == 3 ? T_choice + PORT_ROW_FILM : T_yes, 0);
	}
	port_copy(W_setup_help, PORT_PE "advanced_controls\\advanced_controls_help");
	port_label(W_setup_help, T_size_help, 0);
	port_copy(W_work, PORT_PE "advanced_controls\\advanced_controls_screen");
	port_add(W_work, PORT_ID(W_work_header), 0, 0);
	port_add(W_work, PORT_ID(W_work_text), 0, -160);
	port_on(W_work, _widget_event_button_b, run, PORT_EVENT_STOP, NONE);
	port_on(W_work, _widget_event_button_back, run, PORT_EVENT_NOTHING, NONE);
	port_copy(W_work_header, PORT_PE "header_profile_settings")->background_bitmap.index = NONE;
	port_copy(W_work_text, PORT_PE "advanced_controls\\advanced_controls_help");
	port_label(W_work_text, T_work, 0);

	port_event('D', "menu.room", 0, "refs=%d of=%d chars=%d of=%d children=%d of=%d handlers=%d of=%d", port_refs, (int)NUMBEROF(port_ref), port_chars,
		(int)NUMBEROF(port_text), port_children, (int)NUMBEROF(port_child), port_events, (int)NUMBEROF(port_handler));
	if (port_screens_ok)
	{
		port_unlock_make();
		struct ui_widget_definition *d = ui_widget_definition_get(item);
		struct event_handler_reference *e = d->event_handler_references.address;
		for (i = 0; i < d->event_handler_references.count; i++)
			if (TEST_FLAG(e[i].flags, _event_handler_open_widget_bit)) e[i].ui_widget_tag.index = PORT_ID(W_settings);
	}
	else
		port_log("!settings screens: a piece is missing, menu left as it was");
}
/* 1080P is sent 30 times per second: only 15 and 30 come out even. What was chosen for the other resolutions is kept (20 runs as 15, 60 as 30),
   and comes back with them. port_rate_wish: the place in the whole list */
enum { PORT_ROW_RATE = 3, PORT_HELP_1080 = 28 };
static short port_rate_wish;
static struct widget_instance *port_spinner(struct widget_instance *row)
{
	struct widget_instance *w = row->children;
	while (w && w->widget_type != _widget_type_spinner_list) w = w->next;
	return w;
}
/* the second rate is "20 FPS", at 1080 lines "30 FPS": its first letter */
static wchar_t *port_rate_second(void)
{
	struct unicode_string_list_string_reference *r = port_list[T_choice + PORT_ROW_RATE - PORT_WIDGETS].string_references.address;
	return r[1].string.address;
}
static boolean port_rate_limit(struct widget_instance *list)
{
	struct widget_instance *row = list->children, *size, *rate;
	short i;
	if (!row || !(size = port_spinner(row))) return FALSE;
	for (i = 0; row && i < PORT_ROW_RATE; i++) row = row->next;
	if (!row || !(rate = port_spinner(row))) return FALSE;
	if (PORT_IS_1080(size->parameters.list_parameters.current_list_item_index))
	{
		if (rate->parameters.list_parameters.number_of_items != 2)
		{
			rate->parameters.list_parameters.number_of_items = 2;
			rate->parameters.list_parameters.current_list_item_index = port_rate_wish > 1;
			*port_rate_second() = '3';
		}
		else if (rate->parameters.list_parameters.current_list_item_index != (port_rate_wish > 1))
			port_rate_wish = port_rate_wish > 1 ? 0 : 2;
		return TRUE;
	}
	if (rate->parameters.list_parameters.number_of_items == 2)
	{
		rate->parameters.list_parameters.number_of_items = 4;
		*port_rate_second() = '2';
		rate->parameters.list_parameters.current_list_item_index = port_rate_wish;
	}
	port_rate_wish = rate->parameters.list_parameters.current_list_item_index;
	return FALSE;
}
/* the work of a report goes on or its result is still shown */
static boolean port_report_there(void) { return port_update_state && port_update_job == JOB_REPORT; }
/* the name of a screen for the log: ours use tags of other things */
char const *port_screen_name(long tag)
{
	if (!port_is_tag(tag)) return tag_get_name(tag);
	switch (tag - PORT_TAG_BASE)
	{
	case W_settings: return "settings";
	case W_version: return "settings/about";
	case W_update: return "settings/update";
	case W_report: return "settings/report";
	case W_unlock: return "new profile";
	case W_display: return "settings/display";
	case W_ask: return "settings/restart";
	case W_setup: return "setup";
	case W_work: return "setup/work";
	}
	return "own";
}
/* A new profile: we ask first whether all levels should be open. The game's buttons for it lead to our question, and the answer does what
   they did (event functions 80, a profile to edit, and 96, a name for a new campaign) */
boolean port_unlock_all;
boolean port_ask_unlock(boolean campaign)
{
	struct event_handler_reference *e = port_widget[W_unlock_list].event_handler_references.address;
	short i;
	port_unlock_all = FALSE;
	if (!port_screens_ok) return FALSE;
	for (i = 0; i < port_widget[W_unlock_list].event_handler_references.count; i++)
		e[i].ui_widget_tag.index = campaign ? PORT_LOADED(PORT_MM "new_campaign_creating_profile")
											: PORT_LOADED(PORT_MM "settings_select\\player_setup\\create_and_edit_player_profile_screen");
	return TRUE;
}
static void port_unlock_make(void)
{
	static char const *const from[] = { PORT_MM "load_campaign_player_profile", PORT_MM "player_profiles_select\\empty_profile_selected_text",
		PORT_MM "player_profiles_select\\empty_profile_selected_create_new_option", PORT_MP "coop\\player1_profile_select_screen",
		PORT_MP "coop\\player2_profile_select_screen", PORT_MM "settings_select\\player_setup\\player_profile_select_screen" };
	long to = PORT_LOADED(PORT_MM "new_campaign_creating_profile"), item = PORT_LOADED(PORT_MM "main_menu_item_load_camp"), tag;
	struct conditional_widget_reference *c;
	struct ui_widget_definition *d;
	int i, k, found = 0;
	for (i = 0; i < NUMBEROF(from); i++)
	{
		struct event_handler_reference *e;
		if ((tag = PORT_LOADED(from[i])) == NONE) continue;
		d = ui_widget_definition_get(tag);
		for (e = d->event_handler_references.address, k = 0; k < d->event_handler_references.count; k++, e++)
			if (TEST_FLAG(e->flags, _event_handler_run_function_bit) && (e->function == 80 || e->function == 96))
			{
				e->function = e->function == 96 ? PORT_EVENT_NEW_CAMPAIGN : PORT_EVENT_NEW_PROFILE;
				e->ui_widget_tag.index = PORT_ID(W_unlock);
				found++;
			}
	}
	if (item != NONE) /* CAMPAIGN without any profile yet */
		for (d = ui_widget_definition_get(item), c = d->conditional_widget_references.address, k = 0;
			 k < d->conditional_widget_references.count; k++, c++)
			if (c->ui_widget_tag.index == to)
			{
				c->ui_widget_tag.index = PORT_ID(W_unlock);
				found++;
			}
	port_event('D', "menu.unlock", 0, "places=%d", found);
}
/* the first level begins by itself after a new campaign's name and its difficulty: with all open, the list of levels comes instead */
static void port_unlock_next(void)
{
	long saving = PORT_LOADED(PORT_MM "new_campaign_saving_profile");
	long list = PORT_LOADED(PORT_MM "solo_level_select\\solo_level_select_screen"),
		 difficulty = PORT_LOADED(PORT_MM "difficulty_select\\difficulty_select_list_screen");
	struct ui_widget_definition *d;
	struct event_handler_reference *e;
	int k;
	if (saving == NONE || list == NONE || difficulty == NONE) return;
	d = ui_widget_definition_get(saving);
	for (e = d->event_handler_references.address, k = 0; k < d->event_handler_references.count; k++, e++)
		if (TEST_FLAG(e->flags, _event_handler_open_widget_bit)) e->ui_widget_tag.index = port_unlock_all ? list : difficulty;
}
static boolean port_panel_make(struct widget_instance *widget); /* settings_panel.h */
static void port_match_leave(void);
boolean port_screen_event(struct widget_instance *widget, struct event_record *event, short function, boolean *widget_deleted)
{
	struct widget_instance *row, *w;
	short i;
	boolean restart;
	if (function == PORT_EVENT_CREATED)
	{
		port_settings_proven();
		for (i = 0, row = widget->children; row && i < PORT_ROWS; row = row->next, i++)
			if ((w = port_spinner(row)))
				w->parameters.list_parameters.current_list_item_index = port_keep_choices ? port_choice[i] : port_choice_get(i);
		port_rate_wish = port_keep_choices ? port_choice[PORT_ROW_RATE] : port_choice_get(PORT_ROW_RATE);
		port_rate_limit(widget);
		port_keep_choices = FALSE;
	}
	else if (function == PORT_EVENT_ACCEPT)
	{
		port_choice[PORT_ROW_FILM] = port_choice_get(PORT_ROW_FILM); /* not asked in a level */
		for (i = 0, row = widget->children; row && i < PORT_ROWS; row = row->next, i++)
			if ((w = port_spinner(row))) port_choice[i] = w->parameters.list_parameters.current_list_item_index;
		if (port_rate_limit(widget)) port_choice[PORT_ROW_RATE] = port_rate_wish;
		restart = port_sizes[port_choice[0]] != port_running[0] || port_choice[S_shape] != port_running[1] ||
			(we_are_at_the_main_menu && port_choice[PORT_ROW_FILM] &&
				port_film_needs(!port_set[S_film])); /* the film is made before the menu */
		if (restart)
		{ /* B in the box comes back here, choices kept */
			port_keep_choices = TRUE;
			ui_widget_launch_widget(widget, PORT_ID(W_ask));
		}
		else
		{
			for (i = 0; i < PORT_ROWS; i++) port_choice_set(i, port_choice[i]);
			port_settings_apply();
			port_settings_save();
			widget_instance_go_back_to_previous(widget);
		}
		ui_play_audio_feedback_sound(_audio_feedback_forward);
		*widget_deleted = TRUE;
	}
	else if (function == PORT_EVENT_PANEL)
	{
		if (port_panel_make(widget))
		{
			ui_widget_launch_widget(widget, PORT_ID(W_display));
			*widget_deleted = TRUE;
			ui_play_audio_feedback_sound(_audio_feedback_forward);
		}
		else
			ui_play_audio_feedback_sound(_audio_feedback_failure); /* another player has the page open */
	}
	else if (function == PORT_EVENT_SETUP_CREATED)
	{
		for (i = 0, row = widget->children; row && i < PORT_SETUP_ROWS; row = row->next, i++)
			if ((w = port_spinner(row)))
			{
				if (i == 3)
				{
					w->parameters.list_parameters.current_list_item_index = port_set[S_film];
					break;
				}
				boolean must = port_setup_sizes[i] == port_size_shown() || port_first_start_have(port_setup_sizes[i]);
				w->parameters.list_parameters.current_list_item_index = !must;
				if (must) w->parameters.list_parameters.number_of_items = 1;
			}
	}
	else if (function == PORT_EVENT_SETUP_START)
	{
		int mask = 1 << port_size_shown();
		long index = tag_loaded(BITMAP_GROUP_TAG, "ui\\shell\\main_menu\\halo_logo");
		struct bitmap_data *logo = index == NONE ? NULL : bitmap_group_get_bitmap_from_sequence(index, 0, 0);
		unsigned long const *h = NULL;
		for (i = 0, row = widget->children; row && i < 3; row = row->next, i++)
			if ((w = port_spinner(row)) && !w->parameters.list_parameters.current_list_item_index) mask |= 1 << port_setup_sizes[i];
		if (row && (w = port_spinner(row)) && port_set[S_film] != w->parameters.list_parameters.current_list_item_index)
		{
			port_film_again();
			port_set[S_film] = w->parameters.list_parameters.current_list_item_index;
			port_settings_save();
		}
		if (logo && logo->width == 1024 && logo->height == 256 && logo->format == _bitmap_format_dxt5)
			h = _texture_cache_bitmap_get_hardware_format(logo, TRUE, TRUE);
		port_first_start_start(mask, h ? (unsigned char const *)(0x80000000 | h[1]) : NULL);
		ui_play_audio_feedback_sound(_audio_feedback_forward);
		ui_widget_launch_widget(widget, PORT_ID(W_work));
		*widget_deleted = TRUE;
	}
	else if (function == PORT_EVENT_UPDATE)
		port_update_wanted = TRUE;
	else if (function == PORT_EVENT_REPORT)
	{
		port_report_wanted = FALSE;
		port_report_id[0] = 0; /* a new report */
	}
	else if (function == PORT_EVENT_REPORT_GO)
	{
		if (!port_report_wanted && (!port_report_there() || port_update_state == UPDATE_FAILED))
		{
			if ((w = widget->children ? port_spinner(widget->children) : NULL)) i = w->parameters.list_parameters.current_list_item_index;
			port_report_problem = port_problems[w && i >= 0 && i < NUMBEROF(port_problems) ? i : NUMBEROF(port_problems) - 1];
			port_report_wanted = TRUE;
			port_update_stop = 1; /* a try that failed ends first */
			ui_play_audio_feedback_sound(_audio_feedback_forward);
		}
	}
	else if (function == PORT_EVENT_UPDATE_GO)
	{
		if (port_update_state == UPDATE_THERE && !port_update_go && port_update_list[port_update_at].build != PORT_BUILD)
		{
			port_update_go = port_update_at + 1;
			ui_play_audio_feedback_sound(_audio_feedback_forward);
		}
	}
	else if (function == PORT_EVENT_NOTES_UP || function == PORT_EVENT_NOTES_DOWN)
		port_notes_top += function == PORT_EVENT_NOTES_UP ? -54 : 54; /* port_notes_draw keeps it in the text */
	else if (function == PORT_EVENT_UPDATE_BACK)
	{ /* the work ends by itself, port_update_frame waits for it */
		port_update_wanted = port_report_wanted = FALSE;
		port_update_stop = 1;
		if (port_update_state != UPDATE_READY)
		{
			ui_play_audio_feedback_sound(_audio_feedback_backward);
			widget_instance_go_back_to_previous(widget);
			*widget_deleted = TRUE;
		}
	}
	else if (function == PORT_EVENT_NEW_PROFILE || function == PORT_EVENT_NEW_CAMPAIGN)
		return port_ask_unlock(function == PORT_EVENT_NEW_CAMPAIGN);
	else if (function == PORT_EVENT_UNLOCK_GO)
	{
		struct event_handler_reference *e = port_widget[W_unlock_list].event_handler_references.address;
		boolean campaign = e->ui_widget_tag.index == PORT_LOADED(PORT_MM "new_campaign_creating_profile");
		w = widget->children ? port_spinner(widget->children) : NULL;
		port_unlock_all = w && w->parameters.list_parameters.current_list_item_index == 1;
		if (campaign) port_unlock_next();
		return ui_widget_event_handler_function_invoke(widget, event, campaign ? 96 : 80, widget_deleted);
	}
	else if (function == PORT_EVENT_STOP)
		port_first_start_stop();
	else if (function == PORT_EVENT_RESTART)
	{
		if (port_choice[PORT_ROW_FILM] && !port_set[S_film]) port_film_again();
		for (i = 0; i < PORT_ROWS; i++) port_choice_set(i, port_choice[i]);
		port_settings_save();
		if (!we_are_at_the_main_menu)
		{
			if (network_game_is_active())
				port_match_leave();
			else
				game_state_save_to_persistent_storage(); /* as SAVE AND QUIT does: without it the level would start over */
		}
		port_settings_restart();
	}
	return TRUE;
}
void port_screen_input(struct widget_instance *list, short function)
{
	struct widget_instance *w, *about = list->parameters.list_parameters.extended_description;
	short i = 0, n = 0;
	boolean only = function == PORT_INPUT_DISPLAY && port_rate_limit(list);
	if (!about) return;
	for (w = list->children; w && w != list->focused_child; w = w->next, i++)
		if (function == PORT_INPUT_DISPLAY && port_spinner(w))
			n += i == PORT_ROW_RATE ? 4 : port_spinner(w)->parameters.list_parameters.number_of_items;
	if (!w) return;
	if (function == PORT_INPUT_SETUP)
		about->parameters.text_box_parameters.string_list_index = i == 3
			? 4 + port_spinner(w)->parameters.list_parameters.current_list_item_index
			: port_setup_sizes[i] == port_size_shown() ? 3
													   : i;
	else if (function == PORT_INPUT_DISPLAY)
		about->parameters.text_box_parameters.string_list_index = only && i == PORT_ROW_RATE && port_rate_wish > 1
			? PORT_HELP_1080
			: n + (port_spinner(w) ? port_spinner(w)->parameters.list_parameters.current_list_item_index : 0);
	else if (about->children && about->children->next)
	{
		about->children->animation_data.current_frame_index = 3;
		about->children->visible = i == 0; /* the soldier; the television and the logo are drawn below */
		about->children->next->parameters.text_box_parameters.string_list_index = i;
	}
}
/* the row of versions: there when there is something to choose, first on the newest */
static void port_update_choose(struct widget_instance *screen)
{
	static boolean filled;
	struct unicode_string_list_string_reference *r = port_list[T_versions - PORT_WIDGETS].string_references.address;
	struct widget_instance *list = screen->children, *w;
	int i, k, n = port_update_count;
	wchar_t *to;
	char line[24];
	while (list && list->ui_widget_tag_index != PORT_ID(W_update_list)) list = list->next;
	if (!list || !list->children || !(w = port_spinner(list->children))) return;
	list->visible = port_update_state == UPDATE_THERE && !port_update_wanted && n > 1;
	if (port_update_state != UPDATE_THERE || port_update_wanted)
	{
		filled = FALSE;
		port_update_at = 0;
		return;
	}
	if (!filled)
	{
		for (i = 0; i < n; i++)
		{
			snprintf(line, sizeof line, "%s%s", port_update_list[i].name,
				port_update_list[i].build == PORT_BUILD ? " (YOURS)" : i ? "" : " (NEWEST)");
			to = r[i].string.address;
			for (k = 0; line[k]; k++) to[k] = line[k];
			to[k] = 0;
			r[i].string.size = (k + 1) * sizeof(wchar_t);
		}
		w->parameters.list_parameters.number_of_items = n;
		w->parameters.list_parameters.current_list_item_index = 0;
		filled = TRUE;
	}
	port_update_at = w->parameters.list_parameters.current_list_item_index;
	if (port_update_at < 0 || port_update_at >= n) port_update_at = 0;
}
static void port_update_say(void)
{
	static char const *const why[] = {
		"The network did not start.\rConnect the cable, then start the game again.", "The network gave this console no address.\rIs the cable connected?",
		"The update server was not found.\rIs the internet reachable?", "The update server does not answer.\rTry again later.",
		"The connection was not secure, so it was ended.", "The update server has no update right now.\rTry again later.",
		"The connection was cut off. Nothing was changed.\rTry again.", "The update is not signed by this project.\rNothing was changed.",
		"Your original default.xbe is needed. Put it in\rthe game's folder as default-original.xbe.", "The update is damaged. Nothing was changed.\rTry again later.",
		"There is not enough memory.\rStart the game again, then try once more.", "The hard drive could not be written.\rIs it full? Nothing was changed.",
		[WHY_PRINTING] = "This version does not support your printing of\rthe disc yet. Choose 0.87.0 or later.",
	};
	char line[200];
	struct unicode_string_list_string_reference *r = port_list[T_update - PORT_WIDGETS].string_references.address;
	wchar_t *to = r->string.address;
	int k;
	switch (port_update_wanted ? UPDATE_LOOKING : port_update_state)
	{
	case UPDATE_LOOKING: snprintf(line, sizeof line, "Looking for a new version..."); break;
	case UPDATE_THERE:
		k = port_update_list[port_update_at].build;
		if (k == PORT_BUILD)
			snprintf(line, sizeof line, "You have %s version, %s.\rPress B to go back.", port_update_at ? "this" : "the newest", PORT_VERSION);
		else
			snprintf(line, sizeof line, "Version %s is %s. You have %s.\rPress A to install it, B to go back.",
				port_update_list[port_update_at].name, k > PORT_BUILD ? "available" : "older", PORT_VERSION);
		break;
	case UPDATE_FETCHING: snprintf(line, sizeof line, "Downloading version %s.\rPress B to stop.", port_update_version); break;
	case UPDATE_MAKING: snprintf(line, sizeof line, "Building version %s from your own game.", port_update_version); break;
	case UPDATE_WRITING: snprintf(line, sizeof line, "Writing version %s to the hard drive.", port_update_version); break;
	case UPDATE_READY: snprintf(line, sizeof line, "Version %s is ready.\rThe game starts again now.", port_update_version); break;
	case UPDATE_FAILED: snprintf(line, sizeof line, "%s", why[port_update_why]); break;
	default: line[0] = 0;
	}
	for (k = 0; line[k]; k++) to[k] = line[k];
	to[k] = 0;
	r->string.size = (k + 1) * sizeof(wchar_t);
}
/* the page of reports: what happens, then how it went */
static void port_report_say(void)
{
	static char const *const why[] = {
		"The network did not start.\rConnect the cable, then start the game again.", "The network gave this console no address.\rIs the cable connected?",
		"The report server was not found.\rIs the internet reachable?", "The report server does not answer.\rTry again later.",
		"The connection was not secure, so it was ended.", "The report server gave a strange answer.\rTry again later.",
		"The connection was cut off.\rTry again.", "", "", "", "There is not enough memory.\rStart the game again, then try once more.",
		"The logs could not be read.", "Too many reports came in today.\rTry again tomorrow.", "The report server is closed right now.\rTry again later.",
		"The report server did not take the report.\rIs this the newest version? See UPDATE."
	};
	char line[400];
	struct unicode_string_list_string_reference *r = port_list[T_report - PORT_WIDGETS].string_references.address;
	wchar_t *to = r->string.address;
	int k, n, space, column;
	if (port_report_wanted || port_report_there() && port_update_state == UPDATE_LOOKING)
		snprintf(line, sizeof line, "Sending the report...\rPress B to stop.");
	else if (!port_report_there())
		snprintf(line, sizeof line,
			"Sends the logs of the last five starts:\rversion, settings, levels, speed and errors.\rNot sent: your profiles or saved games.\rReports are deleted after "
			"180 days.\rPress A to send, B to go back.");
	else if (port_update_state == UPDATE_FAILED)
		snprintf(line, sizeof line, "%s\rPress A to try again, B to go back.", why[port_update_why]);
	else
	{
		n = snprintf(line, sizeof line, "Thank you! The report has arrived.\rYour code is %s\r", port_report_code);
		for (k = 0, space = -1, column = 0; port_report_message[k]; k++) /* the server's words, in lines that fit */
		{
			line[n] = port_report_message[k];
			if (line[n] == ' ') space = n;
			n++;
			if (++column > 46 && space >= 0)
			{
				line[space] = '\r';
				column = n - 1 - space;
				space = -1;
			}
		}
		snprintf(line + n, sizeof line - n, "%sPress B to go back.", k ? "\r" : "");
	}
	for (k = 0; line[k]; k++) to[k] = line[k];
	to[k] = 0;
	r->string.size = (k + 1) * sizeof(wchar_t);
}
/* part of a menu picture, at any size */
static void port_piece(
	char const *name, short frame, short sx, short sy, short sw, short sh, short x, short y, short w, short h, real alpha)
{
	struct rasterizer_dynamic_screen_geometry_parameters parameters;
	rectangle2d to, from;
	long index = tag_loaded(BITMAP_GROUP_TAG, name);
	struct bitmap_data *bitmap;
	if (index == NONE || !(bitmap = bitmap_group_get_bitmap_from_sequence(index, 0, frame))) return;
	to.x0 = x;
	to.y0 = y;
	to.x1 = x + w;
	to.y1 = y + h;
	from.x0 = from.y0 = 0;
	from.x1 = sw;
	from.y1 = sh;
	port_crop_x = (float)sx / bitmap->width;
	port_crop_y = (float)sy / bitmap->height;
	draw_bitmap_in_rect(bitmap, &to, &from, NULL, PIXEL32_FROM_ALPHA(fast_ftol(alpha * 255.f)) | PIXEL32_RGB_MASK, &parameters, FALSE);
	port_crop_x = port_crop_y = 0.f;
}
static void port_pause_draw(struct widget_instance *widget, point2d offset); /* settings_panel.h */
static void port_bar(real *shown, real to, point2d offset, real a) /* how far: it glides from one step to the next */
{
	rectangle2d r;
	*shown = to < *shown ? to : *shown + (to - *shown) * .05f;
	r.x0 = offset.x + 68;
	r.x1 = offset.x + 550;
	r.y0 = offset.y + 232;
	r.y1 = offset.y + 248;
	draw_quad(&r, PIXEL32_FROM_ALPHA(fast_ftol(a * 160.f)) | 0x1c3f70);
	r.x0 += 2;
	r.y0 += 2;
	r.y1 -= 2;
	r.x1 = r.x0 + (short)(478 * *shown);
	if (r.x1 > r.x0) draw_quad(&r, PIXEL32_FROM_ALPHA(fast_ftol(a * 255.f)) | 0x4aa0ff);
}
/* the release notes of the chosen version, below the message: headings, paragraphs, items, code and tables. The web page has read the Markdown
   already (patcher/notes.py); here they are only set in lines that fit. Whatever comes, a byte these letters do not have becomes a space */
enum { NOTE_BOLD = 1, NOTE_LEANS = 2, NOTE_CODE = 4, NOTE_LINK = 8, NOTE_HEAD = 16 }; /* the first four as in the file */
enum { NOTE_TEXT, NOTE_POINT, NOTE_RULE, NOTE_BOX };
enum { NOTES_LEFT = 70, NOTES_TOP = 220, NOTES_BOTTOM = 404, NOTES_COLUMNS = 6 };
static struct {
	struct font_header *small, *large;
	long small_index, large_index;
	short n, x, y, room, line, space; /* line: the height of one */
} port_set_notes;
#define NS port_set_notes
static wchar_t port_note_letter(char c) { return c > ' ' && c <= '~' ? c == '|' ? '/' : c : ' '; } /* draw_string takes | as a sign of its own */
static short port_note_width(char c, unsigned char style)
{
	struct font_character *l = font_get_character_by_ascii_code(style & NOTE_HEAD ? NS.large : NS.small, port_note_letter(c));
	return l ? l->character_width : 0;
}
static struct port_note *port_note_add(short at, short letters, short x, short w, unsigned char look, unsigned char style)
{
	struct port_note *p;
	if (NS.n >= NUMBEROF(port_menus.note)) return NULL;
	p = &port_menus.note[NS.n++];
	p->at = at;
	p->letters = letters;
	p->x = x;
	p->y = NS.y;
	p->w = w;
	p->look = look;
	p->style = style;
	return p;
}
static void port_note_put(char const *text, short at, unsigned char style)
{
	struct port_note *p = NS.n ? &port_menus.note[NS.n - 1] : NULL;
	short w = port_note_width(text[at], style);
	if (p && p->look == NOTE_TEXT && p->style == style && p->y == NS.y && p->at + p->letters == at && p->x + p->w == NS.x && p->letters < 150)
	{
		p->letters++;
		p->w += w;
	}
	else
		port_note_add(at, 1, NS.x, w, NOTE_TEXT, style);
	NS.x += w;
}
/* the words from i to the end of their block, broken where they do not fit; the other lines begin at hang. Returns the end */
static short port_note_words(char const *text, short i, short hang, unsigned char base, boolean code)
{
	unsigned char style = base;
	boolean fresh = FALSE; /* on a line begun because the last was full */
	while (text[i] && text[i] != '\n')
	{
		unsigned char s = style;
		short w = 0, k;
		if ((text[i] & 0xf0) == 0x10)
		{
			style = base | text[i++] & 15;
			continue;
		}
		if (text[i] == ' ')
		{
			if (!fresh) port_note_put(text, i, style);
			i++;
			continue;
		}
		for (k = i; text[k] && text[k] != '\n' && text[k] != ' '; k++) /* the whole word, which can change its style */
			if ((text[k] & 0xf0) == 0x10) s = base | text[k] & 15;
			else w += port_note_width(text[k], s);
		for (; i < k; i++)
		{
			if ((text[i] & 0xf0) == 0x10)
			{
				style = base | text[i] & 15;
				continue;
			}
			if (NS.x > hang && (NS.x + w > NS.room && !fresh || NS.x + port_note_width(text[i], style) > NS.room))
			{
				NS.x = hang;
				NS.y += NS.line;
				fresh = TRUE;
				if (code) port_note_add(0, 0, 0, NS.room, NOTE_BOX, 0);
			}
			port_note_put(text, i, style);
			w = 0; /* only a word longer than a line is broken again */
			fresh = FALSE;
		}
	}
	return i;
}
/* the rows of a table that follow each other. A column is as wide as its widest cell; what has no room on the right is left out:
   notes.py check sees to it that there is room */
static short port_note_table(char const *text, short i)
{
	enum { GAP = 16 };
	short wide[NOTES_COLUMNS] = { 0 }, k = i, w, c, x;
	unsigned char style;
	while (text[k] == 't' || text[k] == 'T')
	{
		style = text[k] == 'T' ? NOTE_BOLD : 0;
		if (!text[++k]) return k;
		for (k++, w = c = 0;; k++)
		{
			if (!text[k] || text[k] == '\n' || text[k] == '\t')
			{
				if (c < NOTES_COLUMNS) wide[c] = MAX(wide[c], w);
				w = 0;
				c++;
				if (text[k] != '\t') break;
			}
			else if ((text[k] & 0xf0) != 0x10)
				w += port_note_width(text[k], style);
		}
		if (text[k]) k++;
	}
	while (text[i] == 't' || text[i] == 'T')
	{
		boolean head = text[i] == 'T';
		unsigned char base = head ? NOTE_BOLD | NOTE_LINK << 3 : 0; /* 64: the colour of the headings */
		style = base;
		NS.x = x = 0;
		for (i += 2, c = 0; text[i] && text[i] != '\n'; i++)
			if (text[i] == '\t')
			{
				x += c < NOTES_COLUMNS ? wide[c] + GAP : NS.room;
				c++;
				NS.x = x;
				style = base;
			}
			else if ((text[i] & 0xf0) == 0x10)
				style = base | text[i] & 15;
			else if (NS.x + port_note_width(text[i], style) <= NS.room)
				port_note_put(text, i, style);
		for (x = -GAP, c = 0; c < NOTES_COLUMNS && wide[c]; c++) x += wide[c] + GAP;
		NS.y += NS.line;
		port_note_add(0, 0, 0, MIN(x, NS.room), NOTE_RULE, head);
		NS.y += 2;
		if (text[i]) i++;
	}
	return i;
}
/* returns the height of it all */
static short port_notes_set(char const *text, short room)
{
	short i = 0, k;
	char kind, last = 0;
	NS.n = NS.y = 0;
	NS.room = room;
	while (text[i] && text[i + 1] && NS.n < NUMBEROF(port_menus.note))
	{
		short depth = text[i + 1] >= '0' && text[i + 1] <= '3' ? text[i + 1] - '0' : 0, x = 14 * depth;
		unsigned char style = 0;
		kind = text[i];
		if (last)
			NS.y += kind == 'h' ? 10 : last == 'h' ? 3 : (kind == 'l' || kind == 'n') && (last == 'l' || last == 'n') ? 3 : kind == 'c' && last == 'c' ? 0 : 8;
		last = kind;
		if (kind == 't' || kind == 'T')
		{
			i = port_note_table(text, i);
			last = 't';
			continue;
		}
		i += 2;
		NS.x = x;
		if (kind == 'h') style = NOTE_HEAD | NOTE_LINK << 3;
		else if (kind == 'l')
		{
			port_note_add(0, 0, x, 0, NOTE_POINT, depth);
			NS.x = x = x + 14;
		}
		else if (kind == 'n') /* the other lines begin below the first word */
		{
			for (k = i; text[k] && text[k] != ' ' && text[k] != '\n'; k++)
				if ((text[k] & 0xf0) != 0x10) x += port_note_width(text[k], 0);
			x += NS.space;
		}
		else if (kind == 'c')
		{
			port_note_add(0, 0, 0, NS.room, NOTE_BOX, 0);
			NS.x = x = 8;
		}
		i = port_note_words(text, i, x, style, kind == 'c');
		if (text[i]) i++;
		NS.y += NS.line + (kind == 'h' ? 2 : 0);
	}
	return NS.y;
}
static void port_note_quad(point2d offset, short x, short y, short w, short h, unsigned long color, real a) /* inside the page */
{
	rectangle2d r;
	r.x0 = offset.x + NOTES_LEFT + x;
	r.x1 = r.x0 + w;
	r.y0 = offset.y + MAX(NOTES_TOP, y);
	r.y1 = offset.y + MIN(NOTES_BOTTOM, y + h);
	if (r.y1 > r.y0) draw_quad(&r, PIXEL32_FROM_ALPHA(fast_ftol(a * 255.f)) | color);
}
static void port_notes_draw(point2d offset, real whole)
{
	static int shown; /* the build whose lines are ready */
	static short high;
	static real at; /* glides to where the player wants to be */
	struct update_notes const *notes = port_update_notes;
	rectangle2d r, clip;
	wchar_t to[160];
	short const page = NOTES_BOTTOM - NOTES_TOP, room = port_wide > 1.f ? 562 : 472; /* letters are drawn up to 640 only */
	short i, k, pass;
	NS.small_index = tag_loaded(FONT_GROUP_TAG, SMALL_UI_FONT_TAG_NAME);
	NS.large_index = port_widget[W_update_text].font_tag.index;
	if (!notes || port_update_state != UPDATE_THERE || port_update_wanted || NS.small_index == NONE)
	{
		shown = port_notes_top = 0;
		return;
	}
	for (i = 0; i < port_update_notes_count && notes[i].build != port_update_list[port_update_at].build; i++);
	if (i == port_update_notes_count || !notes[i].text[0])
	{
		shown = 0;
		return;
	}
	if (NS.large_index == NONE) NS.large_index = NS.small_index;
	NS.small = tag_get(FONT_GROUP_TAG, NS.small_index);
	NS.large = tag_get(FONT_GROUP_TAG, NS.large_index);
	if (shown != notes[i].build)
	{
		shown = notes[i].build;
		NS.line = NS.small->ascending_height + NS.small->descending_height + MIN(NS.small->leading_height, 2);
		NS.space = port_note_width(' ', 0);
		high = port_notes_set(notes[i].text, room);
		port_notes_top = 0;
		at = 0.f;
	}
	port_notes_top = MAX(0, MIN(port_notes_top, high - page));
	at += (port_notes_top - at) * .25f;
	if (at - port_notes_top < .6f && port_notes_top - at < .6f) at = port_notes_top;
	clip.x0 = 0;
	clip.x1 = 640;
	clip.y0 = offset.y + NOTES_TOP;
	clip.y1 = offset.y + NOTES_BOTTOM;
	for (pass = 0; pass < 2; pass++) /* what lies behind the letters first */
		for (k = 0; k < NS.n; k++)
		{
			struct port_note const *p = &port_menus.note[k];
			boolean head = p->style & NOTE_HEAD;
			struct font_header *font = head ? NS.large : NS.small;
			short y = NOTES_TOP + p->y - (short)at, j;
			real_argb_color color = { 1.f, .72f, .85f, 1.f };
			short const out = MAX(NOTES_TOP - y, y + (p->look == NOTE_RULE ? 1 : NS.line - 2) - NOTES_BOTTOM);
			real a = whole;
			if (out > 0) a *= 1.f - out / 10.f; /* a line that is cut fades away */
			if (a <= 0.f) continue;
			if (!pass)
			{
				if (p->look == NOTE_BOX) port_note_quad(offset, -2, y, p->w + 4, NS.line, 0x0b2f63, a * .7f);
				else if (p->look == NOTE_RULE) port_note_quad(offset, 0, y, p->w, 1, 0x4aa0ff, a * (p->style ? .9f : .35f));
				else if (p->look == NOTE_POINT)
				{
					port_note_quad(offset, p->x + 2, y + NS.small->ascending_height / 2, 5, 5, 0x4aa0ff, a);
					if (p->style) port_note_quad(offset, p->x + 3, y + NS.small->ascending_height / 2 + 1, 3, 3, 0x06142c, a);
				}
				else if (p->style & NOTE_CODE) port_note_quad(offset, p->x - 1, y, p->w + 2, NS.line - 1, 0x0b2f63, a * .8f);
				if (p->look == NOTE_TEXT && p->style & NOTE_LINK) port_note_quad(offset, p->x, y + NS.small->ascending_height + 2, p->w, 1, 0x4aa0ff, a);
				continue;
			}
			if (p->look != NOTE_TEXT) continue;
			for (j = 0; j < p->letters && j < NUMBEROF(to) - 1; j++) to[j] = port_note_letter(notes[i].text[p->at + j]);
			to[j] = 0;
			if (p->style & (NOTE_LINK | NOTE_LINK << 3)) color.red = .36f, color.green = .68f;
			else if (p->style & (NOTE_BOLD | NOTE_CODE)) color.red = color.green = 1.f;
			color.alpha = a;
			r.x0 = offset.x + NOTES_LEFT + p->x;
			r.x1 = offset.x + 640;
			r.y0 = offset.y + y;
			r.y1 = r.y0 + 2 * (font->ascending_height + font->descending_height + font->leading_height);
			draw_string_set_draw_mode(head ? NS.large_index : NS.small_index, NONE, _text_justification_left, 0, &color);
			if (p->style & NOTE_LEANS)
			{
				port_letter_lean = .22f;
				port_letter_base = r.y0 + font->ascending_height;
			}
			rasterizer_draw_unicode_string(&r, &clip, NULL, 0, to);
			if (p->style & NOTE_BOLD) /* the same once more, a little to the right, without a shadow */
			{
				port_letter_shift = .7f;
				rasterizer_text_set_shadow_color(1);
				rasterizer_draw_unicode_string(&r, &clip, NULL, 0, to);
				rasterizer_text_set_shadow_color(0);
			}
			port_letter_lean = port_letter_shift = 0.f;
		}
	if (high <= page) return;
	port_note_quad(offset, room + 10, NOTES_TOP, 4, page, 0x1c3f70, whole * .63f); /* there is more: where in the text this is */
	port_note_quad(offset, room + 10, NOTES_TOP + (short)(at * page / high), 4, page * page / high, 0x4aa0ff, whole);
}
#undef NS
/* what has no picture of its own in the game: the titles, set in letters of its other titles, and the television of its split screen
   picture without the split */
static void port_screen_draw(struct widget_instance *widget, point2d offset)
{
	static char const title[] = PORT_PE "header_edit_profile_settings", play[] = PORT_MP "header_multiplayer", tv[] = PORT_MP "mp_options";
	short x = offset.x + 35, y = offset.y + 11;
	real a;
	if (!port_is_tag(widget->ui_widget_tag_index)) return;
	if (!we_are_at_the_main_menu)
	{
		port_pause_draw(widget, offset);
		return;
	}
	a = widget_instance_get_cumulative_alpha_modifier(widget);
	switch (widget->ui_widget_tag_index - PORT_TAG_BASE)
	{
	case W_settings_header:
		port_piece(title, 0, 0, 0, 26, 59, x, y, 26, 59, a);
		port_piece(title, 0, 255, 0, 200, 59, x + 26, y, 200, 59, a);
		break;
	case W_display_header:
		port_piece(title, 0, 0, 0, 28, 59, x, y, 28, 59, a);
		port_piece(title, 0, 50, 0, 30, 59, x + 28, y, 30, 59, a);
		port_piece(title, 0, 393, 0, 22, 59, x + 58, y, 22, 59, a);
		port_piece(play, 0, 125, 0, 79, 59, x + 80, y, 79, 59, a);
		port_piece(title, 0, 245, 0, 210, 59, x + 159, y, 210, 59, a);
		break;
	case W_version_header: /* no title has a B: this one is a P on the lower part of a D */
	{
		static char const load[] = PORT_MM "solo_level_select\\header_load_level",
						  setup[] = PORT_PE "controller_edit\\header_profile_controller_setting";
		port_piece(load, 0, 69, 0, 23, 59, x + 29, y, 23, 59, a);
		port_piece(title, 0, 114, 0, 20, 46, x + 54, y, 20, 46, a);
		port_piece(title, 0, 52, 46, 21, 13, x + 54, y + 46, 21, 13, a);
		port_piece(setup, 0, 48, 0, 24, 59, x + 76, y, 24, 59, a);
		port_piece(setup, 0, 309, 0, 21, 59, x + 100, y, 21, 59, a);
		port_piece(setup, 0, 290, 0, 20, 59, x + 122, y, 20, 59, a);
		break;
	}
	case W_setup_header:
	case W_work_header:
		port_piece(title, 0, 0, 0, 26, 59, x, y, 26, 59, a);
		port_piece(title, 0, 255, 0, 44, 59, x + 26, y, 44, 59, a);
		port_piece(title, 0, 80, 0, 21, 59, x + 70, y, 21, 59, a);
		port_piece(play, 0, 57, 0, 23, 59, x + 91, y, 23, 59, a);
		port_piece(title, 0, 112, 0, 22, 59, x + 114, y, 22, 59, a);
		port_piece(title, 0, 415, 0, 40, 59, x + 136, y, 40, 59, a);
		break;
	case W_work:
		if (port_first_start_state <= 2)
		{
			static real shown;
			int left, picture;
			port_bar(&shown, (port_first_start_film ? port_first_start_film_done(&left, &picture) : port_first_start_done) * .001f, offset, a);
		}
		break;
	case W_update_header: /* U P D A T E, from three titles */
		port_piece(title, 0, 0, 0, 28, 59, x, y, 28, 59, a);
		port_piece(play, 0, 57, 0, 23, 59, x + 28, y, 23, 59, a);
		port_piece(title, 0, 112, 0, 22, 59, x + 51, y, 22, 59, a);
		port_piece(title, 0, 50, 0, 22, 59, x + 73, y, 22, 59, a);
		port_piece(PORT_MM "solo_level_select\\header_load_level", 0, 69, 0, 23, 59, x + 95, y, 23, 59, a);
		port_piece(title, 0, 80, 0, 21, 59, x + 118, y, 21, 59, a);
		port_piece(title, 0, 28, 0, 22, 59, x + 139, y, 22, 59, a);
		port_piece(title, 0, 415, 0, 40, 59, x + 161, y, 40, 59, a);
		break;
	case W_update:
		port_update_choose(widget);
		port_notes_draw(offset, a);
		if (port_update_state >= UPDATE_FETCHING && port_update_state <= UPDATE_READY)
		{
			static real shown;
			port_bar(&shown, port_update_done * .001f, offset, a);
		}
		break;
	case W_update_text: port_update_say(); break;
	case W_unlock_header: /* P R O F I L E */
		port_piece(title, 0, 0, 0, 28, 59, x, y, 28, 59, a);
		port_piece(title, 0, 112, 0, 138, 59, x + 28, y, 138, 59, a);
		port_piece(title, 0, 415, 0, 40, 59, x + 166, y, 40, 59, a);
		break;
	case W_report_header: /* R E P O R T */
		port_piece(title, 0, 0, 0, 28, 59, x, y, 28, 59, a);
		port_piece(title, 0, 134, 0, 21, 59, x + 28, y, 21, 59, a);
		port_piece(title, 0, 28, 0, 22, 59, x + 49, y, 22, 59, a);
		port_piece(title, 0, 112, 0, 22, 59, x + 71, y, 22, 59, a);
		port_piece(title, 0, 155, 0, 25, 59, x + 93, y, 25, 59, a);
		port_piece(title, 0, 134, 0, 21, 59, x + 118, y, 21, 59, a);
		port_piece(title, 0, 80, 0, 21, 59, x + 139, y, 21, 59, a);
		port_piece(title, 0, 415, 0, 40, 59, x + 160, y, 40, 59, a);
		break;
	case W_report:
	{
		struct widget_instance *list = widget->children;
		while (list && list->ui_widget_tag_index != PORT_ID(W_report_list)) list = list->next;
		if (list) list->visible = !port_report_wanted && (!port_report_there() || port_update_state == UPDATE_FAILED);
		break;
	}
	case W_report_text: port_report_say(); break;
	case W_work_text:
		if (port_first_start_film)
		{
			char line[128];
			int left, picture, k;
			struct unicode_string_list_string_reference *r =
				(struct unicode_string_list_string_reference *)port_list[T_work - PORT_WIDGETS].string_references.address + 6;
			wchar_t *to = r->string.address;
			port_first_start_film_done(&left, &picture);
			k = left < 0 ? 0 : (left + 59) / 60;
			if (left < 0)
				snprintf(line, sizeof line, "Building the enhanced intro, frame %d of 962.\rPress B to stop.", picture + 1);
			else if (picture < 481)
				snprintf(line, sizeof line, "Building the enhanced intro, frame %d of 962.\rAbout %d minute%s left. Press B to stop.",
					picture + 1, k, k == 1 ? "" : "s");
			else
				snprintf(line, sizeof line,
					"Building the enhanced intro, frame %d of 962.\rAbout %d minute%s left. Press B for only 30 FPS.", picture + 1, k,
					k == 1 ? "" : "s");
			for (k = 0; line[k] && k < 127; k++) to[k] = line[k];
			to[k] = 0;
			r->string.size = (k + 1) * sizeof(wchar_t);
		}
		widget->parameters.text_box_parameters.string_list_index = port_first_start_film ? 6
			: port_first_start_state > 2                                                 ? port_first_start_state
			: port_first_start_size == 1                                                 ? 0
			: port_first_start_size == 2                                                 ? 1
																						 : 2;
		break;
	case W_about:
		if (widget->children && !widget->children->visible)
		{
			x = offset.x + 334;
			y = offset.y + 92;
			if (widget->children->next && widget->children->next->parameters.text_box_parameters.string_list_index >= 2)
			{
				port_piece(PORT_MM "halo_logo", 0, 0, 0, 640, 256, offset.x + 281, y + 33, 300, 120, a);
				break;
			}
			port_piece(tv, 0, 82, 19, 134, 50, x, y, 201, 75, a);
			port_piece(tv, 0, 82, 65, 134, 4, x, y + 75, 201, 6, a);
			port_piece(tv, 0, 82, 73, 134, 64, x, y + 81, 201, 96, a);
		}
		break;
	}
}
/* every picture: gives the updater's thread its turn, and ends its work when the page has closed */
static void port_update_frame(void)
{
	static unsigned long since;
	if (!port_update_state)
	{
		if (port_update_wanted || port_report_wanted) port_update_open(port_update_wanted ? JOB_UPDATE : JOB_REPORT);
		port_update_wanted = port_report_wanted = FALSE;
		return;
	}
	attract_mode_reset_timer();
	if (port_update_state != UPDATE_READY) since = widget_globals.current_system_milliseconds;
	else if (widget_globals.current_system_milliseconds - since > 2500) port_update_restart(); /* long enough to be read */
	if (port_update_stop && port_update_state != UPDATE_READY) port_update_over();
	if (port_update_stop ? port_update_state != UPDATE_READY : port_update_notes_wait || port_update_state < (port_update_go ? UPDATE_READY : UPDATE_THERE)) Sleep(27); /* as port_setup_frame; also for the end of the work, or it would take seconds */
}
/* every picture: the setup is over, the menu may open */
static void port_setup_frame(void)
{
	static unsigned long since;
	short i;
	if (!port_first_start_holds || !port_screens_ok) return;
	attract_mode_reset_timer();
	for (i = 0; i < MAXIMUM_GAMEPADS && !widget_globals.active_widgets[i]; i++);
	if (i == MAXIMUM_GAMEPADS && we_are_at_the_main_menu && !bink_playback_active())
		ui_widget_load_by_name_or_tag(NULL, PORT_ID(port_first_start_state || port_first_start_direct() ? W_work : W_setup), NULL, NONE,
			NONE, NONE, NONE); /* closed somehow */
	if (!port_first_start_state && port_first_start_direct() && i < MAXIMUM_GAMEPADS && we_are_at_the_main_menu)
		port_first_start_start(0, NULL);
	if (port_first_start_state == 1)
		Sleep(port_first_start_film ? 60 : 27); /* the game waits for the next picture in a loop, and the work of lower priority would never
		                                           have its turn: 30 pictures per second and the rest for the work */
	if (port_first_start_state < 2)
	{
		since = widget_globals.current_system_milliseconds;
		return;
	}
	if (widget_globals.current_system_milliseconds - since < (port_first_start_state == 2 ? 700 : 8000)) return;
	port_first_start_end();
	ui_widgets_close_all();
	ui_widget_load_by_name_or_tag(MAIN_MENU_WIDGET_NAME, NONE, NULL, NONE, NONE, NONE, NONE);
}
