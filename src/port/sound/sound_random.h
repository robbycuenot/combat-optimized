/* option sound_own_random: chance in the sound code (which recording, pitch, a skipped sound) has a row of numbers of its own
   (port_sound_seed). How many it takes depends on real time and on what is in memory; with 0 they come out of the row that also moves
   particles, so a sound more or less gives other particles after it. Heard is no difference: chance is chance. Never the numbers of the
   game step. Include it after all other headers: the functions of real_math.h are made before any file of the game begins. */
#define SOUND_SEED (port_opt[O_sound_own_random] ? port_sound_seed() : get_global_local_random_seed_address())
#define local_random_range(lower_bound, upper_bound) seed_random_range(SOUND_SEED, lower_bound, upper_bound)
#define real_local_random() real_seed_random(SOUND_SEED)
#define real_local_random_range(lower_bound, upper_bound) real_seed_random_range(SOUND_SEED, lower_bound, upper_bound)
