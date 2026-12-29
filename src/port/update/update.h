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
	UPDATE_FAILED, /* port_update_why says why */
	UPDATE_SENT /* the report is there, port_report_code */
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
	WHY_DRIVE,
	WHY_BUSY,
	WHY_CLOSED,
	WHY_REFUSED,
	WHY_PRINTING /* the original is of a printing this version does not know */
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
/* the release notes, notes2.bin: made by patcher/notes.py, which describes the form, each ends in 0. NULL until they are there, and again when the player has chosen */
extern struct update_notes {
	int build;
	char text[4092];
} *volatile port_update_notes;
extern int volatile port_update_notes_count, port_update_notes_wait /* 1: they are on their way */;
/* SETTINGS, REPORT A PROBLEM: the same connection and the same borrowed memory, report.h */
enum { JOB_UPDATE, JOB_REPORT };
extern int volatile port_update_job;
extern char const *port_report_problem; /* one of the words of docs/reports.md */
extern char port_report_id[33]; /* empty: a new report. Kept for another try after a failure, so that the server knows it is the same */
extern char port_report_code[16], port_report_message[161]; /* the server's answer */
void port_update_open(int job); /* the page opens: looks for a new version, or sends a report */
int port_update_over(void); /* the page closes: 0 while the work has not ended yet */
void port_update_restart(void); /* starts the new version */
void port_update_first(void); /* at the start of the program: is this a new version that still has to take its place? */
