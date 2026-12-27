/* taking an object or a light out of the list of a cluster without walking the list, and adding without searching a free place twice. (Included by reference_lists.h; only cluster_partitions.c uses it)
   A partition has two arrays, one entry of each for every pair of object and cluster. Both are always filled and emptied together, so both entries of a pair have the same number.
   Remembered for each entry: the one before it in its list. That is only a hint: it counts if that entry is in use and does point here. Loaded games and new levels need nothing special */
#define OBJECTS_REFERENCES 2048
struct objects_list { struct data_array *array; short before[OBJECTS_REFERENCES]; };
static struct objects_list objects_lists[3]; static int objects_list_count, objects_list_last = -1;
static __inline struct objects_list *objects_list_of(struct data_array const *array)
{
	int i; for (i = 0; i < objects_list_count; i++) if (objects_lists[i].array == array) return &objects_lists[i];
	return 0;
}
static void objects_list_add(struct data_array *array, long *first, long datum_index)
{
	struct data_reference *data = (struct data_reference *)array->data; struct objects_list *l = objects_list_of(array); long old = *first, index; int last = objects_list_last;
	if (l && last >= array->first_free_absolute_index && !data[last].identifier) array->first_free_absolute_index = last;      /* the first free place, just found in the other array */
	reference_list_add(array, first, datum_index); index = *first;
	if (l) { objects_list_last = -1; if (index != old && old != NONE) l->before[old & (OBJECTS_REFERENCES - 1)] = (short)index; }
	else objects_list_last = index != old ? (int)(index & 0xffff) : -1;
}
static void objects_list_remove(struct data_array *array, long *first, long datum_index, int at)
{
	struct data_reference *data = (struct data_reference *)array->data, *r = &data[at]; struct objects_list *l = objects_list_of(array); long before = -1, index;
	if (!l && objects_list_count < 3) { l = &objects_lists[objects_list_count++]; l->array = array; }
	if (l && at < OBJECTS_REFERENCES && r->identifier && r->datum_index == datum_index)
	{
		long *link = 0; index = DATUM_INDEX_NEW(at, r->identifier);
		if (*first == index) link = first;
		else { struct data_reference *b = &data[before = l->before[at] & (OBJECTS_REFERENCES - 1)]; if (b->identifier && b->next_reference_index == index) link = &b->next_reference_index; }
		if (link)
		{
			datum_delete(array, index); *link = r->next_reference_index;
			if (link != first && r->next_reference_index != NONE) l->before[r->next_reference_index & (OBJECTS_REFERENCES - 1)] = (short)before;
			return;
		}
	}
	for (before = -1; *first != NONE; first = &r->next_reference_index)                 /* walk, as the original, and note the order on the way */
	{
		index = *first; r = &data[index & 0xffff];
		if (l && before >= 0) l->before[index & (OBJECTS_REFERENCES - 1)] = (short)before;
		if (r->datum_index == datum_index) { datum_delete(array, index); *first = r->next_reference_index; if (l && before >= 0 && *first != NONE) l->before[*first & (OBJECTS_REFERENCES - 1)] = (short)before; return; }
		before = index & 0xffff;
	}
}
#define reference_list_add(array, first, datum_index) objects_list_add(array, first, datum_index)
#define reference_list_remove(array, first, datum_index) objects_list_remove(array, first, datum_index, (int)(reference_index & 0xffff))      /* reference_index: the entry of the pair in the other array, in cluster_partition_disconnect */
