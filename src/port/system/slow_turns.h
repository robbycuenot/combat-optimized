/* 1920x1080 in heavy scenes: more than two steps of the game in one turn of the main loop, so that the game keeps its speed below 15 pictures
   per second. Included by main.c.

   The original lets a turn count for 1/15 s at most, two steps. At 10 pictures per second the game then runs at two thirds of its speed.
   That also hides a single long stop (the disk), and keeps a processor that is too slow for its steps from falling further behind.
   Here a turn may count for up to O_steps_per_picture steps, but
   - only while pictures are slow all the time: one of the last four turns must have been longer than 1/15 s too. A single stop counts as
     before;
   - only as many as the processor does in half of the time that has gone by, by the measured time of a step. So steps never make the next
     picture later by more than they make up for;
   - what is over the limit is dropped, as in the original. Nothing is owed to later turns.
   What differs from the original: the game is as fast as at 15 and more pictures. All steps of a turn get the same buttons and view, as the
   two steps did, so the player's answer comes in fewer, larger pieces. In system link the original has no such limit (main_update_time).
   Option: O_steps_per_picture, 0 or up to 2: as the original; 3 to 7. Only at 1080 lines. */
#include "port/system/processor.h"
extern int port_mhz;
unsigned long port_step_us; /* a step of the game, on average */
real port_turn_most = 1.f; /* steps a button that is held counts for in this turn: player_control.c */
static real port_turn_limit(real seconds)
{
	static int slow;
	int most = MIN(port_opt[O_steps_per_picture], 7), fit;
	real limit = 1.f / 15.f;

	port_turn_most = 1.f;
	if (most <= 2 || !PORT_1080)
	{
		slow = 0;
		return limit;
	}
	fit = port_step_us ? (int)(seconds * 500000.f / port_step_us) : 2;
	if (fit < most) most = fit;
	if (slow && most > 2)
	{
		limit = most * (1.f / 30.f);
		port_turn_most = MIN(seconds, limit) * 30.f;
	}
	if (seconds > 1.f / 15.f + .001f)
		slow = 4;
	else if (slow)
		slow--;

	return limit;
}
static void port_step_time(unsigned long from, short steps)
{
	unsigned long us;

	if (steps <= 0) return;
	us = (processor_clock() - from) / port_mhz / steps;
	if (us > 40000) us = 40000; /* a wait for the disk is not the step's work */
	port_step_us = port_step_us ? (port_step_us * 7 + us) / 8 : us;
}
