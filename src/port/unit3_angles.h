/* euler_angles2d_from_vector3d (two arc tangents and a root, about 300 cycles) with the last answers kept: a unit that stands still asks for the same few directions
   several times in every step (aiming, wanted aiming, looking, wanted looking, then the aiming and looking screens of its bones), and again in the next step.
   The answer depends on the three numbers only, and all their bits are compared, so nothing has to be forgotten at a new level or a loaded game.
   An entry of zeros is right as it is: the angles of (0, 0, 0) are (0, 0). */
struct unit3_angles { long key[3]; real_euler_angles2d angles; long unused[3]; };
static struct unit3_angles unit3_known_angles[64] __attribute__((aligned(32)));
static __inline void unit3_angles_from_vector(real_euler_angles2d *angles, real_vector3d const *vector)
{
	long const *key = (long const *)vector; unsigned long h = (unsigned long)key[0] ^ ((unsigned long)key[1] << 1) ^ ((unsigned long)key[2] << 2); struct unit3_angles *e;
	h ^= h >> 15; h ^= h >> 7; e = &unit3_known_angles[h & 63];
	if (e->key[0] != key[0] || e->key[1] != key[1] || e->key[2] != key[2])
	{
		euler_angles2d_from_vector3d(&e->angles, vector);
		e->key[0] = key[0]; e->key[1] = key[1]; e->key[2] = key[2];
	}
	*angles = e->angles;
}
