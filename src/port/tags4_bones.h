/* between two steps an object's bones are placed only when somebody asks for them (most objects are not on the screen). (Included in objects.c; the rest is in interp.h)
   Everybody gets bones through object_get_node_matrices; the two functions in objects.c that write them ask first as well */
#ifndef PORT_OFFCHECK
#define PORT_OFFCHECK 0
#endif
enum { TAGS4_BONES = 1, TAGS4_STILL = 2, TAGS4_SWAY = 4 };
#ifdef TAGS4_BITS
#define TAGS4_ON(bit) (TAGS4_BITS & (bit))           /* for tests */
#else
#define TAGS4_ON(bit) (PORT_OFFCHECK || (port_opt[O_tags4] & (bit)))         /* (the frozen game does not know the option) */
#endif
static unsigned long tags4_waiting[MAXIMUM_OBJECTS_PER_MAP / 32], tags4_mixed[MAXIMUM_OBJECTS_PER_MAP / 32]; static int tags4_any;      /* one bit per object: nobody has asked for its bones yet; they are in tags4_store */
static short tags4_held[MAXIMUM_OBJECTS_PER_MAP];                            /* its entry in port_held, only good while one of the bits is set */
/* the bones in between: the object keeps those of the last step, so nothing has to be put back. When it is full: in the object, as before */
#ifndef TAGS4_STORE
#define TAGS4_STORE (40 * 1024)
#endif
static byte tags4_store[TAGS4_STORE] __attribute__((aligned(64))); static int tags4_store_top;
static real_matrix4x3 *tags4_bones_at(unsigned long slot);
static void tags4_settle(unsigned long slot);
/* the bones of this object while a picture is made; 0: they are where they always are */
static __inline real_matrix4x3 *tags4_bones(long object_index)
{
	unsigned long slot = (unsigned long)object_index & 0xffff;
	return tags4_any && (tags4_waiting[slot >> 5] | tags4_mixed[slot >> 5]) >> (slot & 31) & 1 ? tags4_bones_at(slot) : 0;
}
/* before somebody writes bones into the object: the ones in between have to stand there, as they are put back later */
static __inline void tags4_write(long object_index) { if (tags4_bones(object_index)) tags4_settle((unsigned long)object_index & 0xffff); }
