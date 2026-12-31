/* The particles of one kind in one go (render_particles.c, those that always face the viewer). The same numbers as build_sprite, step by step, but what holds for all of them is worked out
   once, and what the drawing of one does not need is left out: behind the eye or beside the picture a particle only counts. Whatever is unusual (the first of every bitmap, a size of 0,
   thin smoke) goes through build_sprite. Included by render_sprite.c. */
boolean smoke_particles_wanted(short orientation) { return orientation == _build_sprite_normal && !debug_sprites && !port_opt[O_test_effect_groups] && !(port_thin > 0.f); }

static real const smoke_mirror[2][4] __attribute__((aligned(16))) = { { 0.f, 0.f, 0.f, 0.f }, { -0.f, -0.f, -0.f, -0.f } };
/* port_corners_get for one that faces the viewer, without its multiplications by 0; b: x0 x1 y0 y1 of what is drawn of the sprite */
static __inline __attribute__((always_inline)) void smoke_corners_get(struct bitmap_group_sprite const *sprite, __m128 b, __m128 origin4, unsigned long flags, real scale, real sine, real cosine, __m128 *px, __m128 *py)
{
	__m128 x0 = _mm_sub_ps(_mm_shuffle_ps(b, b, _MM_SHUFFLE(0, 1, 1, 0)), PORT_SPLAT(sprite->bounds.x0 + sprite->registration_point.x)), y0 = _mm_sub_ps(PORT_SPLAT(sprite->bounds.y0 + sprite->registration_point.y), _mm_shuffle_ps(b, b, _MM_SHUFFLE(2, 2, 3, 3))), s = PORT_SPLAT(sine), c = PORT_SPLAT(cosine), size = PORT_SPLAT(scale);
	*px = _mm_add_ps(_mm_mul_ps(_mm_xor_ps(_mm_sub_ps(_mm_mul_ps(x0, c), _mm_mul_ps(y0, s)), _mm_load_ps(smoke_mirror[flags >> _particle_u_mirror_bit & 1])), size), _mm_shuffle_ps(origin4, origin4, 0x00));
	*py = _mm_add_ps(_mm_mul_ps(_mm_xor_ps(_mm_add_ps(_mm_mul_ps(y0, c), _mm_mul_ps(x0, s)), _mm_load_ps(smoke_mirror[flags >> _particle_v_mirror_bit & 1])), size), _mm_shuffle_ps(origin4, origin4, 0x55));
}
static __attribute__((noinline)) void smoke_corners_trimmed(struct bitmap_group_sprite const *sprite, real_rectangle2d const *box, real_vector3d const *origin, unsigned long flags, real scale, real sine, real cosine, __m128 out[2])
{
	__m128 o = _mm_movelh_ps(_mm_unpacklo_ps(_mm_load_ss(&origin->i), _mm_load_ss(&origin->j)), _mm_load_ss(&origin->k));
	smoke_corners_get(sprite, _mm_loadu_ps(&box->x0), o, flags, scale, sine, cosine, out, out + 1);
}

/* records: key and particle, up to end; last: of the kinds after this one too */
void smoke_particles(struct build_sprite_data *data, struct particle_definition const *definition, struct particle_datum *particles, long const (*records)[2], long const (*end)[2], long const (*last)[2], real *total_radius, short *rendered_count)
{
	struct shader_effect const *shader = data->shader; struct render_frustum const *f = &render.frustum;
	struct bitmap_group const *bitmap_group = bitmap_group_get(data->bitmap_group_index);
	real const initial = definition->initial_radius_modifier, change = definition->final_radius_modifier - initial, screen_j = f->projection_world_to_screen.j, screen_i = f->projection_world_to_screen.i, width_factor = definition->runtime_oo_width, cutoff = definition->lod_cutoff, minimum_pixels = definition->minimum_pixels, fade_in = definition->fade_in_time, fade_out = definition->fade_out_time;
	real const kx = f->world_to_view.forward.k, ky = f->world_to_view.left.k, kz = f->world_to_view.up.k, kp = f->world_to_view.position.z;
	real const m00 = f->projection_matrix[0][0], m11 = f->projection_matrix[1][1], m20 = f->projection_matrix[2][0], m21 = f->projection_matrix[2][1];
	__m128 const project = _mm_setr_ps(m00, m11, m00, m11), skew = _mm_setr_ps(m20, m21, m20, m21), one = _mm_set1_ps(1.f), minus_one = _mm_set1_ps(-1.f), least_of = PORT_SPLAT(global_null_rectangle3d->x0), most_of = PORT_SPLAT(global_null_rectangle3d->x1);
	boolean const alpha_blend = shader && shader->effect.framebuffer_blend_function == _shader_framebuffer_blend_function_alpha_blend, no_second = shader && shader->effect.secondary_map.index == NONE;
	boolean const fade_alone = shader && !alpha_blend && !TEST_FLAG(shader->effect.flags, _shader_effect_uses_nonlinear_tint_bit), trims = port_opt[O_trimmed_sprites] && (alpha_blend || (shader && port_trims_black(shader))) && no_second, outlines = port_opt[O_sprite_outlines] != 0, empties = port_opt[O_test_faded_sprites] != 0 && alpha_blend;
	boolean const leaves_out = port_opt[O_sprites_out_of_view] && !TEST_FLAG(data->flags, _build_sprites_first_person_bit), unseen = leaves_out && port_usual_projection(), faded_out = leaves_out && rasterizer_debug_options.draw_environment_fog && alpha_blend && no_second, records_depth = smoke_wanted(data), records_cloud = !records_depth && cloud_wanted(data);
	long known_bitmap = NONE, group_index = NONE; struct bitmap_data *bitmap = NULL; struct build_sprite_group *group = NULL; real width = 0.f; boolean power_of_two = FALSE;
	real total = *total_radius; short rendered = *rendered_count;

	for (; records < end; records++)
	{
		struct particle_datum *particle = &particles[(*records)[1]];
		real life_time, life_span, radius, distance, pixels, scale, unscaled, fade, coverage, z; real_point3d attached; real_point3d const *world = &particle->position; struct bitmap_group_sprite const *sprite; struct bitmap_group_sequence const *sequence; __m128 origin4, sides, low, high; int quads = 1;

		if (records + 2 < last)
		{
			byte const *next = (byte const *)&particles[records[2][1]];

			__builtin_prefetch(next + 0x00, 0, 3); __builtin_prefetch(next + 0x20, 0, 3); __builtin_prefetch(next + 0x40, 0, 3); __builtin_prefetch(next + 0x60, 0, 3); __builtin_prefetch(next + 0x6c, 0, 3);
		}

		life_time = particle->life_time; life_span = particle->life_span;
		radius = (change * (life_time / life_span) + initial) * particle->radius;

		if (particle->object_index != NONE)
		{
			real_matrix4x3 const *node_matrix;

			if (TEST_FLAG(particle->flags, _particle_attached_to_local_player_bit)) node_matrix = first_person_weapon_get_node_matrix(particle->local_player_index, particle->node_index);
			else if (object_try_and_get_and_verify_type(particle->object_index, NONE)) node_matrix = object_get_node_matrix(particle->object_index, particle->node_index);
			else { particle_delete((short)(*records)[1]); continue; }

			matrix4x3_transform_point(node_matrix, &particle->position, &attached); world = &attached;
		}

		distance = __builtin_fabsf(kx * world->x + ky * world->y + kz * world->z + kp);
		pixels = screen_j / MAX(distance, 0.1f) * radius * 2.f;
		if (!(pixels > cutoff)) continue;

		scale = width_factor * (2.f * radius); fade = 1.f;
		total += radius; rendered++;
		if (pixels < minimum_pixels) scale *= minimum_pixels / pixels;
		if (fade_in > 0.f && life_time < fade_in) fade *= life_time / fade_in;
		if (fade_out > 0.f && life_span - life_time < fade_out) fade *= (life_span - life_time) / fade_out;
		particle->last_rendered_frame_index = render.frame_index;

		if (data->sprite_count >= data->maximum_sprite_count || (unsigned long)(long)particle->sequence_index >= (unsigned long)bitmap_group->sequences.count) continue;		/* build_sprite draws nothing then */
		sequence = (struct bitmap_group_sequence const *)bitmap_group->sequences.address + particle->sequence_index;
		if (sequence->first_bitmap_index == NONE || (unsigned long)(long)particle->frame_index >= (unsigned long)sequence->sprites.count) continue;
		sprite = (struct bitmap_group_sprite const *)sequence->sprites.address + particle->frame_index;

		if (sprite->bitmap_index != known_bitmap || scale == 0.f)
		{	/* another bitmap: known already? */
			known_bitmap = NONE; group = NULL; bitmap = (struct bitmap_data *)bitmap_group->bitmaps.address + sprite->bitmap_index;
			for (group_index = 0; group_index < data->group_count; group_index++) if (data->groups[group_index].bitmap == bitmap) break;
			if (group_index == data->group_count || scale == 0.f)
			{
				build_sprite(data, _build_sprite_normal, particle->sequence_index, particle->frame_index, world, NULL, particle->rotation, scale, &particle->color, fade,
					(TEST_FLAG(particle->flags, _particle_u_mirror_bit) ? FLAG(_build_sprite_u_mirror_bit) : 0) | (TEST_FLAG(particle->flags, _particle_v_mirror_bit) ? FLAG(_build_sprite_v_mirror_bit) : 0));
				continue;
			}
			group = &data->groups[group_index]; known_bitmap = sprite->bitmap_index; width = bitmap->width; power_of_two = !(bitmap->width & (bitmap->width - 1));
		}
		if (!group->vertices || group->sprite_count >= data->maximum_sprite_count + PORT_ROOM(data, group_index)) continue;

		origin4 = port_transform(&f->world_to_view, world);
		z = _mm_cvtss_f32(_mm_movehl_ps(origin4, origin4));
		unscaled = scale; scale = width * scale; if (!power_of_two) unscaled = scale / width;

		/* the empty borders are found out a few in every picture: in the same order as ever, or some sprites would be cut later than before (a difference of 1 in some pixels) */
		if (trims && unscaled * screen_i > -1.4f * z) { real_rectangle2d box; port_trim_known(bitmap, sprite, &box, !alpha_blend); }
		if (z >= 0.f && unseen) { coverage = 0.f; quads = 0; }		/* behind the eye */
		else
		{
			__m128 b = _mm_loadu_ps(&sprite->bounds.x0), zz = _mm_shuffle_ps(origin4, origin4, _MM_SHUFFLE(2, 2, 2, 2)), a, c, big; real rotation_sine = 0.f, rotation_cosine = 1.f; unsigned long flags = particle->flags;
			__m128 px, py, size; pixel32 color_pixel; byte alpha; real color_alpha; boolean trimmed; real_rectangle2d box; byte *to;

			if (particle->rotation != 0.f) port_sine_cosine(particle->rotation, &rotation_sine, &rotation_cosine);
			smoke_corners_get(sprite, b, origin4, flags, scale, rotation_sine, rotation_cosine, &px, &py);
			/* the box around them: x and y; all four are equally far */
			a = _mm_unpacklo_ps(px, py); c = _mm_unpackhi_ps(px, py);
			low = _mm_min_ps(_mm_min_ps(a, c), least_of); high = _mm_max_ps(_mm_max_ps(a, c), most_of);
			low = _mm_min_ps(low, _mm_movehl_ps(low, low)); high = _mm_max_ps(high, _mm_movehl_ps(high, high));

			if (z >= 0.f) { coverage = 0.f; sides = minus_one; }
			else
			{	/* port_view_fraction */
				big = _mm_mul_ps(_mm_add_ps(_mm_mul_ps(project, _mm_movelh_ps(low, high)), _mm_mul_ps(skew, zz)), PORT_SPLAT(-1.f / z));
				a = _mm_max_ps(big, minus_one); c = _mm_min_ps(one, big);
				size = _mm_sub_ps(_mm_movehl_ps(c, c), a); sides = _mm_shuffle_ps(a, c, _MM_SHUFFLE(3, 2, 1, 0));
				coverage = _mm_cvtss_f32(size) * _mm_cvtss_f32(_mm_shuffle_ps(size, size, 0x55)) / 4.f; coverage = MAX(coverage, 0.f);
			}

			if (coverage <= 0.f && unseen) quads = 0;
			else
			{
				trimmed = trims && unscaled * screen_i > -1.4f * z && port_trim_known(bitmap, sprite, &box, !alpha_blend);
				color_pixel = port_color(&particle->color, &color_alpha);
				alpha = fade_alone ? (byte)(fade * UNSIGNED_CHAR_MAX) : (byte)(color_alpha * fade);
				if (trimmed && !alpha && empties) { box.x1 = box.x0; box.y1 = box.y0; }
				color_pixel = (color_pixel & 0x00ffffff) | (unsigned long)alpha << 24;

				if ((trimmed && box.x1 <= box.x0 && leaves_out) || (!alpha && faded_out)) quads = 0;
				else
				{
					__m128 rest, e, g, u, v;
					to = (byte *)group->vertices + sizeof(struct dynamic_unlit_vertex) * NUMBER_OF_VERTICES_PER_SPRITE * group->sprite_count;
					if (trimmed)		/* the size check still sees the whole sprite */
					{
						real_vector3d o; __m128 out[2];
						_mm_storel_pi((__m64 *)&o.i, origin4); o.k = z; smoke_corners_trimmed(sprite, &box, &o, flags, scale, rotation_sine, rotation_cosine, out); px = out[0]; py = out[1]; b = _mm_loadu_ps(&box.x0);
					}
					u = _mm_shuffle_ps(b, b, _MM_SHUFFLE(0, 1, 1, 0)); v = _mm_shuffle_ps(b, b, _MM_SHUFFLE(2, 2, 3, 3));
					a = _mm_unpacklo_ps(px, py); c = _mm_unpackhi_ps(px, py); e = _mm_unpacklo_ps(zz, u); g = _mm_unpackhi_ps(zz, u);

					if (trimmed && outlines && coverage > .02f && group->sprite_count + 3 + data->maximum_sprite_count - data->sprite_count - 1 <= data->maximum_sprite_count + PORT_ROOM(data, group_index))
					{
						unsigned short const *legs = port_boxes[((unsigned long)sprite >> 5) % NUMBEROF(port_boxes)].legs;
						real cut = (real)(legs[0] * legs[0] + legs[1] * legs[1] + legs[2] * legs[2] + legs[3] * legs[3]) * (.5f / 256.f);

						if (cut > .06f * (box.x1 - box.x0) * bitmap->width * (box.y1 - box.y0) * bitmap->height)
						{
							__m128 rows[4]; rows[0] = _mm_movelh_ps(a, e); rows[1] = _mm_movehl_ps(e, a); rows[2] = _mm_movelh_ps(c, g); rows[3] = _mm_movehl_ps(g, c);
							quads = 3; port_put_outline(to, rows, &box, legs, bitmap->width, bitmap->height, color_pixel);
						}
					}
					if (quads == 1)
					{	/* straight through write-combined memory, nothing skipped */
						__m128 color4 = _mm_load_ss((float const *)&color_pixel);
						rest = _mm_unpacklo_ps(_mm_movehl_ps(v, v), color4); v = _mm_unpacklo_ps(v, color4);
						_mm_storel_pi((__m64 *)to, a); _mm_storel_pi((__m64 *)(to + 8), e); _mm_storel_pi((__m64 *)(to + 16), v);
						_mm_storeh_pi((__m64 *)(to + 24), a); _mm_storeh_pi((__m64 *)(to + 32), e); _mm_storel_pi((__m64 *)(to + 40), v);
						_mm_storel_pi((__m64 *)(to + 48), c); _mm_storel_pi((__m64 *)(to + 56), g); _mm_storel_pi((__m64 *)(to + 64), rest);
						_mm_storeh_pi((__m64 *)(to + 72), c); _mm_storeh_pi((__m64 *)(to + 80), g); _mm_storel_pi((__m64 *)(to + 88), rest);
					}
					if (records_depth || records_cloud)
					{
						real pixel = unscaled * screen_i * PORT_OUT_H / (-480.f * z);

						if (!records_depth && !(pixel >= port_opt[O_cloud_layers] % 100)) pixel = -1.f;
						smoke_record(group->vertex_buffer_index, group->sprite_count, quads, records_depth, pixel, _mm_shuffle_ps(low, zz, _MM_SHUFFLE(0, 0, 1, 0)), zz, sides);
					}
				}
			}
		}

		_mm_storel_pi((__m64 *)&data->centroid.x, _mm_add_ps(_mm_loadl_pi(_mm_setzero_ps(), (__m64 const *)&data->centroid.x), origin4)); data->centroid.z += z;

		if (coverage > BIG_SPRITE_SCREEN_COVERAGE)
		{
			build_sprite_globals.screen_coverage += coverage;
			if (build_sprite_globals.big_sprite_count++ > MAXIMUM_BIG_SPRITES)
			{	/* one too many: it counts for the middle, but is not drawn */
				if (quads && (records_depth || records_cloud) && (unsigned long)group->vertex_buffer_index < SMOKE_BUFFERS && smoke_runs[group->vertex_buffer_index].count > 0) { struct smoke_run *r = &smoke_runs[group->vertex_buffer_index]; r->count -= quads; smoke_count--; r->last = smoke_count - 1; }
				continue;
			}
		}
		else build_sprite_globals.screen_coverage += coverage;
		group->sprite_count += quads; data->sprite_count++;
	}

	*total_radius = total; *rendered_count = rendered;
	return;
}
