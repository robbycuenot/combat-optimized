/* the benchmark player (O_test_player): plays through the same input values a controller gives, once per tick, from the state of the game
   and its own fixed random numbers only, so with O_test_fixed_step (every picture is n/60 s of game) a run is the same each time. Included
   in player_control.c */
static struct {
	unsigned long seed;
	long time, target, ticks, detour, dodge, unseen, roam;
	real side, turn, heading;
	real_point3d was;
	real yaw, pitch, i, j;
	unsigned long buttons, player_buttons;
} g_bot;
struct {
	long shots, seen, detours, deaths, targets, grenades;
} port_bot_did;
static real bot_random(void)
{
	g_bot.seed = g_bot.seed * 1664525 + 1013904223;
	return (real)(g_bot.seed >> 8) / 16777216.f;
}
static real bot_angle(real a)
{
	while (a > _pi) a -= 2.f * _pi;
	while (a < -_pi) a += 2.f * _pi;
	return a;
}
static boolean bot_sees(real_point3d const *eye, struct unit_datum *u, long me, long it)
{
	struct collision_result hit;
	real_point3d to = u->object.bounding_sphere_center;
	real_vector3d v;
	v.i = to.x - eye->x;
	v.j = to.y - eye->y;
	v.k = to.z - eye->z;
	return !collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) |
				   FLAG(_collision_test_objects_bit) | _collision_test_objects_sight_blocking_flags,
			   eye, &v, me, &hit) ||
		hit.object_index == it;
}
/* may it walk that way: no drop of more than 4 units a step ahead, and no water */
static boolean bot_ground(real_point3d const *eye, real way, long me)
{
	struct collision_result hit;
	real_point3d p = *eye;
	real_vector3d v;
	v.i = 0.f;
	v.j = 0.f;
	v.k = -4.5f;
	p.x += 1.2f * (real)cos(way);
	p.y += 1.2f * (real)sin(way);
	return collision_test_vector(
			   FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) | FLAG(_collision_test_media_bit), &p,
			   &v, me, &hit) &&
		hit.type != _collision_result_media;
}
static void bot_think(long me, real_euler_angles2d const *facing)
{
	struct unit_datum *unit = unit_get(me), *t;
	real_point3d eye;
	real way, far2 = 0.f, dx, dy;
	boolean sees = FALSE;
	g_bot.i = g_bot.j = g_bot.yaw = g_bot.pitch = 0.f;
	g_bot.buttons = g_bot.player_buttons = 0;
	if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		if (g_bot.ticks >= 0) port_bot_did.deaths++;
		g_bot.ticks = -1;
		g_bot.target = NONE;
		return;
	}
	if (g_bot.ticks < 0) g_bot.ticks = 0;
	g_bot.ticks++;
	unit_get_camera_position(me, &eye);
	if (g_bot.ticks % 8 == 1) /* the nearest enemy; one in sight counts as four times nearer */
	{
		struct object_iterator it;
		struct unit_datum *u;
		real best = 250.f * 250.f;
		long old = g_bot.target;
		g_bot.target = NONE;
		object_iterator_new(&it, _object_mask_unit, 0);
		while ((u = (struct unit_datum *)object_iterator_next(&it)) != NULL)
		{
			real d;
			if (it.index == me || TEST_FLAG(u->object.damage_flags, _object_dead_bit) || u->object.parent_object_index != NONE ||
				!game_team_is_enemy(unit->object.owner_team_index, u->object.owner_team_index))
				continue;
			if (u->object.type == _object_type_vehicle && u->unit.driver_object_index == NONE && u->unit.gunner_object_index == NONE)
				continue;
			dx = u->object.bounding_sphere_center.x - eye.x;
			dy = u->object.bounding_sphere_center.y - eye.y;
			d = dx * dx + dy * dy;
			if (d >= best * 16.f || d >= 250.f * 250.f) continue;
			if (d < 60.f * 60.f && bot_sees(&eye, u, me, it.index)) d /= 16.f;
			if (d < best)
			{
				best = d;
				g_bot.target = it.index;
			}
		}
		if (g_bot.target != old && g_bot.target != NONE) port_bot_did.targets++;
	}
	if (g_bot.roam > 0)
	{
		g_bot.roam--;
		if (g_bot.target != NONE && !bot_sees(&eye, unit_get(g_bot.target), me, g_bot.target)) g_bot.target = NONE;
	} /* could not get to the last one: elsewhere for a while */
	t = g_bot.target != NONE ? (struct unit_datum *)object_try_and_get_and_verify_type(g_bot.target, _object_mask_unit) : NULL;
	if (t && TEST_FLAG(t->object.damage_flags, _object_dead_bit)) t = NULL;
	if (t)
	{
		real_vector3d v;
		real_euler_angles2d a;
		real wrong;
		v.i = t->object.bounding_sphere_center.x - eye.x;
		v.j = t->object.bounding_sphere_center.y - eye.y;
		v.k = t->object.bounding_sphere_center.z - eye.z;
		far2 = v.i * v.i + v.j * v.j;
		sees = bot_sees(&eye, t, me, g_bot.target);
		euler_angles2d_from_vector3d(&a, &v);
		way = a.yaw;
		g_bot.yaw = bot_angle(a.yaw - facing->yaw);
		g_bot.pitch = sees ? a.pitch - facing->pitch : -facing->pitch * .2f;
		wrong = (real)fabs(g_bot.yaw);
		if (sees)
			g_bot.unseen = 0;
		else if (++g_bot.unseen > 240)
		{
			g_bot.unseen = 0;
			g_bot.roam = 450;
			g_bot.heading = way + (bot_random() < .5f ? -1.f : 1.f) * (1.2f + bot_random());
		}
		if (sees)
		{
			port_bot_did.seen++;
			if (wrong < .12f && far2 < 30.f * 30.f && g_bot.ticks % 40 < 28)
			{
				SET_FLAG(g_bot.buttons, _unit_control_weapon_primary_trigger_bit, g_bot.ticks % 8 < 6);
				port_bot_did.shots++;
			}
			if (wrong < .12f && far2 > 16.f && far2 < 200.f && g_bot.ticks % 210 == 30)
			{
				SET_FLAG(g_bot.buttons, _unit_control_throw_grenade_bit, TRUE);
				port_bot_did.grenades++;
			}
			if (far2 < 2.f && g_bot.ticks % 30 < 2) SET_FLAG(g_bot.buttons, _unit_control_use_equipment_bit, TRUE);
			if (--g_bot.dodge < 0)
			{
				g_bot.dodge = 20 + (long)(bot_random() * 40.f);
				g_bot.side = bot_random() < .5f ? -1.f : 1.f;
			}
			way += g_bot.side * (far2 > 100.f ? .6f : far2 > 16.f ? 1.4f : 2.4f);
		}
	}
	else /* nobody near: walk on, look where it goes */
	{
		if (g_bot.ticks % 300 == 1) g_bot.heading += (bot_random() - .5f) * 1.2f;
		way = g_bot.heading;
		g_bot.yaw = bot_angle(way - facing->yaw);
		g_bot.pitch = -facing->pitch * .2f;
	}
	if (g_bot.ticks % 15 == 0) /* no way on: around it for a while */
	{
		dx = unit->object.position.x - g_bot.was.x;
		dy = unit->object.position.y - g_bot.was.y;
		g_bot.was = unit->object.position;
		if (dx * dx + dy * dy < .16f && g_bot.detour <= 0)
		{
			g_bot.detour = 30 + (long)(bot_random() * 45.f);
			g_bot.turn = (bot_random() < .5f ? -1.f : 1.f) * (1.1f + bot_random());
			port_bot_did.detours++;
			if (!t) g_bot.heading += g_bot.turn;
			SET_FLAG(g_bot.buttons, _unit_control_jump_bit, TRUE);
		}
	}
	if (g_bot.detour > 0)
	{
		g_bot.detour--;
		if (t) way += g_bot.turn;
	}
	if (!bot_ground(&eye, way, me)) /* the smallest turn that leads on */
	{
		int k;
		real side = g_bot.turn < 0.f ? -1.f : 1.f;
		for (k = 1; k < 8 && !bot_ground(&eye, way + side * .45f * (real)(k + 1 >> 1) * (k & 1 ? 1.f : -1.f) * 1.5f, me); k++);
		way += side * .45f * (real)(k + 1 >> 1) * (k & 1 ? 1.f : -1.f) * 1.5f;
		if (!t) g_bot.heading = way;
	}
	way = bot_angle(way - facing->yaw);
	g_bot.i = (real)cos(way);
	g_bot.j = (real)sin(way);
	SET_FLAG(g_bot.buttons, _unit_control_action_bit, g_bot.ticks % 300 < 2);
	SET_FLAG(g_bot.player_buttons, _player_control_rotate_weapons_bit, g_bot.ticks % 900 == 899);
}
/* O_test_player = 2: looks for a fight. port_bot_goal: where to go while nobody is near (written over the network); w: set */
volatile struct {
	real x, y;
	long w;
} port_bot_goal;
static struct {
	long target, seen, hide, strafe;
	real side;
	real_point3d last;
} g_fight;
static boolean fight_clear(real_point3d const *eye, real way, long me)
{
	struct collision_result hit;
	real_point3d p = *eye;
	real_vector3d v;
	p.z -= .25f;
	v.i = 1.8f * (real)cos(way);
	v.j = 1.8f * (real)sin(way);
	v.k = .1f;
	return bot_ground(eye, way, me) &&
		!collision_test_vector(FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit) |
				FLAG(_collision_test_objects_bit) | _collision_test_objects_sight_blocking_flags,
			&p, &v, me, &hit);
}
static void bot_fight(long me, real_euler_angles2d const *facing)
{
	struct unit_datum *unit = unit_get(me), *t;
	real_point3d eye;
	real way = 0.f, d = 0.f, dx, dy;
	boolean sees = FALSE, walk = FALSE;
	int k;
	g_bot.i = g_bot.j = g_bot.yaw = g_bot.pitch = 0.f;
	g_bot.buttons = g_bot.player_buttons = 0;
	if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit))
	{
		if (g_bot.ticks >= 0) port_bot_did.deaths++;
		g_bot.ticks = -1;
		g_fight.target = NONE;
		return;
	}
	if (g_bot.ticks <= 0)
	{
		g_bot.ticks = 0;
		memset(&g_fight, 0, sizeof g_fight);
		g_fight.target = NONE;
		g_fight.side = 1.f;
	}
	g_bot.ticks++;
	unit_get_camera_position(me, &eye);
	if (g_bot.ticks % 5 == 1)
	{ /* the nearest living soldier; one in sight counts as three times nearer, the present one as a little nearer */
		struct object_iterator it;
		struct unit_datum *u;
		real best = 1e9f;
		long old = g_fight.target, found = NONE;
		object_iterator_new(&it, _object_mask_unit, 0);
		while ((u = (struct unit_datum *)object_iterator_next(&it)) != NULL)
		{
			real q;
			if (it.index == me || u->object.type != _object_type_biped || TEST_FLAG(u->object.damage_flags, _object_dead_bit) ||
				u->object.parent_object_index != NONE || !game_team_is_enemy(unit->object.owner_team_index, u->object.owner_team_index))
				continue;
			dx = u->object.bounding_sphere_center.x - eye.x;
			dy = u->object.bounding_sphere_center.y - eye.y;
			q = dx * dx + dy * dy;
			if (q > 60.f * 60.f) continue;
			if (it.index == old) q *= .6f;
			if (q < best * 9.f && bot_sees(&eye, u, me, it.index)) q /= 9.f;
			if (q < best)
			{
				best = q;
				found = it.index;
			}
		}
		if (found != old)
		{
			g_fight.target = found;
			g_fight.seen = 0;
			if (found != NONE)
			{
				port_bot_did.targets++;
				g_fight.last = unit_get(found)->object.bounding_sphere_center;
			}
		}
	}
	t = g_fight.target != NONE ? (struct unit_datum *)object_try_and_get_and_verify_type(g_fight.target, _object_mask_unit) : NULL;
	if (t && TEST_FLAG(t->object.damage_flags, _object_dead_bit)) t = NULL;
	if (unit->object.shield_vitality < .3f && g_fight.hide <= 0)
		g_fight.hide = 120;
	else if (g_fight.hide > 0 && (--g_fight.hide, unit->object.shield_vitality > .9f))
		g_fight.hide = 0;
	if (--g_fight.strafe < 0)
	{
		g_fight.strafe = 25 + (long)(bot_random() * 35.f);
		g_fight.side = -g_fight.side;
	}
	if (t)
	{
		real_vector3d v;
		real_euler_angles2d a;
		real wrong;
		sees = bot_sees(&eye, t, me, g_fight.target);
		if (sees || g_bot.ticks % 60 == 0)
		{
			g_fight.last = t->object.bounding_sphere_center;
			if (sees) g_fight.seen = g_bot.ticks;
		}
		v.i = g_fight.last.x - eye.x;
		v.j = g_fight.last.y - eye.y;
		v.k = g_fight.last.z - eye.z;
		d = (real)sqrt(v.i * v.i + v.j * v.j);
		if (sees)
		{
			v.i += t->object.translational_velocity.i * d * .3f;
			v.j += t->object.translational_velocity.j * d * .3f;
		}
		euler_angles2d_from_vector3d(&a, &v);
		way = a.yaw;
		walk = TRUE;
		g_bot.yaw = bot_angle(a.yaw - facing->yaw);
		g_bot.pitch = a.pitch - facing->pitch;
		wrong = (real)fabs(g_bot.yaw) + (real)fabs(g_bot.pitch);
		if (sees)
		{
			port_bot_did.seen++;
			if (d < 25.f && wrong < MAX(.05f, .4f / MAX(d, .5f)))
			{
				SET_FLAG(g_bot.buttons, _unit_control_weapon_primary_trigger_bit, d < 7.f ? g_bot.ticks % 12 < 11 : g_bot.ticks % 12 < 7);
				port_bot_did.shots++;
			}
			if (d > 5.f && d < 14.f && wrong < .15f && g_bot.ticks % 150 == 20)
			{
				SET_FLAG(g_bot.buttons, _unit_control_throw_grenade_bit, TRUE);
				port_bot_did.grenades++;
			}
			way += g_fight.side * (g_fight.hide > 0 ? 2.5f : d > 9.f ? .5f : d > 3.5f ? 1.4f : 2.3f);
		}
		else if (g_fight.hide > 0)
			walk = FALSE; /* out of sight: wait for the shield */
	}
	else if (port_bot_goal.w)
	{
		dx = port_bot_goal.x - eye.x;
		dy = port_bot_goal.y - eye.y;
		way = (real)atan2(dy, dx);
		walk = dx * dx + dy * dy > 4.f;
		g_bot.yaw = bot_angle(way - facing->yaw);
		g_bot.pitch = -facing->pitch * .3f;
	}
	else
		g_bot.yaw = .04f; /* look around */
	if (!walk) return;
	if (g_bot.ticks % 15 == 0)
	{
		dx = unit->object.position.x - g_bot.was.x;
		dy = unit->object.position.y - g_bot.was.y;
		g_bot.was = unit->object.position;
		if (dx * dx + dy * dy < .1f && g_bot.detour <= 0)
		{
			g_bot.detour = 25;
			g_bot.turn = (bot_random() < .5f ? -1.f : 1.f) * 1.4f;
			port_bot_did.detours++;
			SET_FLAG(g_bot.buttons, _unit_control_jump_bit, TRUE);
		}
	}
	if (g_bot.detour > 0)
	{
		g_bot.detour--;
		way += g_bot.turn;
	}
	for (k = 0; k < 11 && !fight_clear(&eye, way + (k & 1 ? 1.f : -1.f) * .3f * (real)(k + 1 >> 1), me); k++);
	if (k == 11)
	{
		if (sees) return;
		k = 0;
	}
	way = bot_angle(way + (k & 1 ? 1.f : -1.f) * .3f * (real)(k + 1 >> 1) - facing->yaw);
	g_bot.i = (real)cos(way);
	g_bot.j = (real)sin(way);
	SET_FLAG(g_bot.buttons, _unit_control_action_bit, g_bot.ticks % 90 < 2);
}
static void port_bot(short local_player, real seconds, struct input_blob *input)
{
	struct player_control *p = player_control_get(local_player);
	real most = seconds * 5.f;
	long now = game_time_get();
	static long last, run;
	extern int port_run;
#ifdef PORT_PLAYER
	return;
#endif
	if (local_player) return;
	if ((now < last && now < 5) || run != port_run)
	{
		run = port_run;
		memset(&g_bot, 0, sizeof g_bot);
		memset(&port_bot_did, 0, sizeof port_bot_did);
		g_bot.seed = 0x4a11;
		g_bot.target = NONE;
		g_bot.time = -1;
	}
	last = now; /* a new level: forget everything, before there is a player */
	if (!port_opt[O_test_player] || p->unit_index == NONE) return;
	if (cinematic_in_progress())
	{
		g_bot.time = now;
		clear_input_blob(input);
		return;
	}
	if (now != g_bot.time)
	{
		g_bot.time = now;
		if (port_opt[O_test_player] == 2)
			bot_fight(p->unit_index, &p->desired_angles);
		else
			bot_think(p->unit_index, &p->desired_angles);
	}
	else { g_bot.player_buttons = 0; }
	clear_input_blob(input);
	input->facing_delta.yaw = PIN(g_bot.yaw, -most, most);
	input->facing_delta.pitch = PIN(g_bot.pitch, -most, most);
	g_bot.yaw -= input->facing_delta.yaw;
	g_bot.pitch -= input->facing_delta.pitch;
	input->throttle.i = g_bot.i;
	input->throttle.j = g_bot.j;
	input->unit_control_flags = g_bot.buttons;
	input->player_control_flags = g_bot.player_buttons;
	input->primary_trigger = TEST_FLAG(g_bot.buttons, _unit_control_weapon_primary_trigger_bit) ? 1.f : 0.f;
}
