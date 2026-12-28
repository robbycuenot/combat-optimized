/* SETTINGS, UPDATE: fetches a new version from the project's page and makes it from the player's own original, see docs/updates.md.
   update.c is always there; work.c, network.c, patch.c and the libraries are in the sections .upd*, loaded while the page is open. */
#pragma once
enum { /* port_update_state */
	UPDATE_NOTHING, /* the page is not open */
	UPDATE_LOOKING,
	UPDATE_THERE, /* the list is there: waits for the player */
	UPDATE_FETCHING,
	UPDATE_MAKING,
	UPDATE_WRITING,
	UPDATE_READY, /* waits for the restart */
	UPDATE_FAILED /* port_update_why says why */
};
enum { /* port_update_why */
	WHY_NETWORK,
	WHY_ADDRESS,
	WHY_NAME,
	WHY_SERVER,
	WHY_SECURE,
	WHY_FILE,
	WHY_CUT,
	WHY_SIGNATURE,
	WHY_ORIGINAL,
	WHY_DAMAGED,
	WHY_MEMORY,
	WHY_DRIVE
};
extern int volatile port_update_state, port_update_why, port_update_done /* of 1000 */, port_update_stop;
extern int volatile port_update_go; /* the player wants this one of the list, counted from 1 */
enum { UPDATE_VERSIONS = 16 };
extern struct update_version {
	int build;
	char name[20];
} port_update_list[UPDATE_VERSIONS + 1]; /* the newest first; the running one is always among them */
extern int volatile port_update_count;
extern char port_update_version[20]; /* the wanted one */
void port_update_open(void); /* the page opens: looks for a new version */
int port_update_over(void); /* the page closes: 0 while the work has not ended yet */
void port_update_restart(void); /* starts the new version */
void port_update_first(void); /* at the start of the program: is this a new version that still has to take its place? */
