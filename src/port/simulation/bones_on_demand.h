/* between two steps an object's bones are placed only when somebody asks for them (most objects are not on the screen). (Included in objects.c; the rest is in interpolation.h)
   Everybody gets bones through object_get_node_matrices; the two functions in objects.c that write them ask first as well */
#ifndef PORT_OFFCHECK
#define PORT_OFFCHECK 0
#endif
enum { STILL_BONES = 1, STILL_STILL = 2, STILL_SWAY = 4 };
#ifdef STILL_BITS
#define STILL_ON(bit) (STILL_BITS & (bit))           /* for tests */
#else
#define STILL_ON(bit) (PORT_OFFCHECK || (port_opt[O_still_objects] & (bit)))         /* (the frozen game does not know the option) */
#endif
static unsigned long still_waiting[MAXIMUM_OBJECTS_PER_MAP / 32], still_mixed[MAXIMUM_OBJECTS_PER_MAP / 32]; static int still_any;      /* one bit per object: nobody has asked for its bones yet; they are in still_store */
static short still_held[MAXIMUM_OBJECTS_PER_MAP];                            /* its entry in port_held, only good while one of the bits is set */
/* the bones in between: the object keeps those of the last step, so nothing has to be put back. When it is full: in the object, as before */
#ifndef STILL_STORE
#define STILL_STORE (40 * 1024)
#endif
static byte still_store[STILL_STORE] __attribute__((aligned(64))); static int still_store_top;
static real_matrix4x3 *still_bones_at(unsigned long slot);
static void still_settle(unsigned long slot);
/* the bones of this object while a picture is made; 0: they are where they always are */
static __inline real_matrix4x3 *still_bones(long object_index)
{
	unsigned long slot = (unsigned long)object_index & 0xffff;
	return still_any && (still_waiting[slot >> 5] | still_mixed[slot >> 5]) >> (slot & 31) & 1 ? still_bones_at(slot) : 0;
}
/* before somebody writes bones into the object: the ones in between have to stand there, as they are put back later */
static __inline void still_write(long object_index) { if (still_bones(object_index)) still_settle((unsigned long)object_index & 0xffff); }
