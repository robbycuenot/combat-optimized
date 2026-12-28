/* Where is a point in the level? The walk down the tree from its root passes 15 to 20 planes. For a small cube around the point start_node.h remembers how far down everything in the cube goes the
   same way: only the last few planes are left. The answer is the same: the planes that are skipped are at least half a unit away from every point in the cube, on the side that was noted. */
#define POINT_STARTS(bit) (port_opt[O_point_starts] & (bit))
/* for particles (port/effects/particle_update_step.h): the walk down that also notes the two planes nearest to the point (number, and the side in bit 15) and how far the nearest and the third
   nearest are. A plane that was skipped counts as one that is as near as it can be. noted: -1 if there is none. Only with port_tree_there() */
long port_tree_point_near(real_point3d const *point, float sizes[3], long noted[2]);
