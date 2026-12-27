/* structure_visibility.c makes it, structure_render.c uses it: the words of render.environment_surface_flags that are not 0 (one in ten), in order,
   and how many surfaces are marked before each. count NONE: not made, look at all words */
enum { PORT_MARKED_WORDS = 1024 };
struct port_marked { long count; struct { unsigned short word, before; } words[PORT_MARKED_WORDS]; };
extern struct port_marked port_marked;
