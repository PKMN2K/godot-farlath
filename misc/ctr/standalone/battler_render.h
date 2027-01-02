/**************************************************************************/
/*  battler_render.h                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#ifndef BATTLER_RENDER_H
#define BATTLER_RENDER_H

// Only active opponents and allies need their UV records. Palettes are
// independent of the pose cache so identical species can share one pose.
namespace Battler {
struct Response {
	C3D_LightLut red, green, blue;
};
static_assert(sizeof(Response) == TABLE_BYTES);

struct Active {
	Response *tables;
	uint8_t *data;
	View view;
	C3D_Tex palette[2][MAX_TEXTURES];
};
static Active *active[ART_SLOTS];

static void release(int id) {
	Active *a = active[id];
	if (!a) {
		return;
	}
	for (auto &bank : a->palette) {
		for (auto &tex : bank) {
			if (tex.data) {
				C3D_TexDelete(&tex);
			}
		}
	}
	free(a->tables);
	free(a->data);
	free(a);
	active[id] = nullptr;
}

static bool prepare(int id) {
	const PartnerData &p = partner_data[id];
	if (!p.material_bytes) {
		return true;
	}
	Header h;
	if (!stream_read(p.material, &h, sizeof(h)) || !header_ok(h, p.material_bytes, meshes[id].n)) {
		return false;
	}
	Active *a = static_cast<Active *>(calloc(1, sizeof(Active)));
	if (!a) {
		return false;
	}
	active[id] = a;
	a->data = static_cast<uint8_t *>(malloc(h.pixels));
	if (!a->data || !stream_read(p.material, a->data, h.pixels) ||
			!a->view.open(a->data, h.pixels, p.material_bytes, meshes[id].n)) {
		return false;
	}
	for (unsigned i = 0; i < h.tracks; ++i) {
		const Track &t = a->view.tracks[i];
		if (motions[id].bones && t.slot != 8 && t.samples > 1 &&
				motions[id].slot[t.slot].samples != (int)t.samples) {
			return false;
		}
	}
	WorldVertex *v = stream + meshes[id].start;
	for (unsigned i = 0; i < h.surfaces; ++i) {
		if (a->view.surfaces[i].flags & REFLECTION) {
			unsigned size = h.surfaces * TABLE_BYTES;
			a->tables = static_cast<Response *>(malloc(size));
			if (!a->tables || !stream_read(p.material + h.pixels, a->tables, size)) {
				return false;
			}
			for (unsigned n = 0; n < h.surfaces; ++n) {
				Response &r = a->tables[n];
				C3D_LightLut *channels[] = { &r.red, &r.green, &r.blue };
				for (C3D_LightLut *lut : channels) {
					for (uint32_t &v : lut->data) {
						if (v > 0xffffff) {
							return false;
						}
					}
				}
			}
			break;
		}
	}
	const Corner *corner = a->view.corners;
	for (unsigned i = 0; i < h.surfaces; ++i) {
		const Surface &s = a->view.surfaces[i];
		for (unsigned n = 0; n < s.count; ++n, ++v, ++corner) {
			v->u = corner->u * (1.f / 2048);
			v->v = corner->v * (1.f / 2048);
			// Keep the packed ink normal for the hull. Effect meshes instead
			// carry the authored color used by their native texture stages.
			v->rgba = (s.flags & EFFECT) ? corner->color : (v->rgba & 0xffffff) | (corner->color & 0xff000000);
		}
	}
	return true;
}

// A validated binding identifies the same storage for staged and
// on-demand uploads. A shared normal/shiny image is allocated only once.
struct TextureSource {
	C3D_Tex &tex;
	const Image &image;
	uint64_t offset;
	bool allocate() const {
		return textureInit(&tex, image.w, image.h, 1, (GPU_TEXCOLOR)image.format) && tex.size == image.size();
	}
};
static TextureSource texture_source(int id, const Unit &binding, bool shiny) {
	Active &a = *active[id];
	const unsigned key = binding.image - 1;
	const Image *pair = a.view.images + key * 2;
	unsigned bank = shiny && pair[0].start != pair[1].start;
	const Image &im = pair[bank];
	return { a.palette[bank][key], im, partner_data[id].material + a.view.h->pixels + im.start };
}
static C3D_Tex *texture_for(int id, const Unit &binding, bool shiny) {
	if (!binding.image) {
		return &paper;
	}
	const auto source = texture_source(id, binding, shiny);
	C3D_Tex &tex = source.tex;
	if (!tex.data) {
		if (!source.allocate() || !stream_read(source.offset, tex.data, tex.size)) {
			stream_error = true;
			return nullptr;
		}
		C3D_TexFlush(&tex);
	}
	C3D_TexSetWrap(&tex, (GPU_TEXTURE_WRAP_PARAM)(binding.wrap & 3), (GPU_TEXTURE_WRAP_PARAM)(binding.wrap >> 2));
	return &tex;
}

static void lighting(Response *tables) {
	static C3D_LightEnv env;
	static C3D_Light key;
	if (!tables) {
		C3D_LightEnvBind(nullptr);
		return;
	}
	if (!key.parent) {
		C3D_LightEnvInit(&env);
		C3D_LightInit(&key, &env);
		C3D_Material surface = {};
		for (int i = 0; i < 3; ++i) {
			surface.diffuse[i] = 1;
			surface.specular1[i] = 1;
		}
		C3D_LightEnvMaterial(&env, &surface);
		C3D_LightEnvBumpMode(&env, GPU_BUMP_AS_BUMP);
		C3D_LightEnvBumpSel(&env, 2);
		C3D_LightEnvBumpNormalZ(&env, true);
		C3D_LightEnvClampHighlights(&env, false);
	}
	C3D_FVec dir = FVec4_New(local_key.x, local_key.y, local_key.z, 0);
	C3D_LightPosition(&key, &dir);
	C3D_LightEnvLut(&env, GPU_LUT_RR, GPU_LUTINPUT_NV, true, &tables->red);
	C3D_LightEnvLut(&env, GPU_LUT_RG, GPU_LUTINPUT_NV, true, &tables->green);
	C3D_LightEnvLut(&env, GPU_LUT_RB, GPU_LUTINPUT_NV, true, &tables->blue);
	C3D_LightEnvBind(&env);
}

static void reset() {
	lighting(nullptr);
	surface_light(false);
	for (int i = 0; i < 3; ++i) {
		uniform(locUV + i, 1, 1, 0, 0);
		C3D_TexBind(i, &paper);
	}
	for (int i = 0; i < 6; ++i) {
		C3D_SetTexEnv(i, nullptr);
	}
	C3D_TexEnv *env = C3D_GetTexEnv(0);
	C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
	C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
	C3D_TexEnvBufUpdate(C3D_Both, 0);
	C3D_TexEnvBufColor(0);
	C3D_StencilTest(false, GPU_ALWAYS, 0, 255, 255);
	C3D_StencilOp(GPU_STENCIL_KEEP, GPU_STENCIL_KEEP, GPU_STENCIL_KEEP);
	C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
	C3D_AlphaTest(true, GPU_GREATER, 10);
	C3D_CullFace(GPU_CULL_NONE);
	C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
	uniform(locPaint, 0, 0, 1.f / 255, 0);
}

static void combine(const Surface &s, bool hull, Response *tables) {
	lighting(tables);
	// Restore all six combiner stages on fire and smoke. For watercolor
	// keep the authored pigment, retaining the native alpha chain on masks,
	// including the iris alpha multiplied by the animated eyelid mask.
	for (int i = 0; i < 6; ++i) {
		const uint32_t *stage = s.stages[i];
		C3D_TexEnv *env = C3D_GetTexEnv(i);
		C3D_TexEnvInit(env);
		if (tables || (s.flags & EFFECT)) {
			env->srcRgb = stage[0] & 0xfff;
			env->opRgb = stage[1] & 0xfff;
			env->funcRgb = stage[2] & 15;
			env->scaleRgb = stage[4] & 3;
		} else if (!i) {
			C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
			C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
		}
		// Stage 2 reads the intermediate alpha even for opaque surfaces.
		if (tables || (s.flags & EFFECT) || (s.alpha & 1)) {
			env->srcAlpha = (stage[0] >> 16) & 0xfff;
			env->opAlpha = (stage[1] >> 12) & 0xfff;
			env->funcAlpha = (stage[2] >> 16) & 15;
			env->scaleAlpha = (stage[4] >> 16) & 3;
		} else if (!i) {
			C3D_TexEnvSrc(env, C3D_Alpha, GPU_TEXTURE0);
		}
		env->color = stage[3];
	}
	// A signed DOT3 reads the third unit in bind space. Leave the alpha
	// combiner, expression mask, effect stages and hull entirely independent.
	const bool mapped = !hull && !tables && (s.flags & BIND_NORMAL);
	if (mapped) {
		C3D_TexEnv *env = C3D_GetTexEnv(0);
		C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE2, GPU_PRIMARY_COLOR);
		C3D_TexEnvFunc(env, C3D_RGB, GPU_DOT3_RGB);
		C3D_TexEnvScale(env, C3D_RGB, GPU_TEVSCALE_4);
		env = C3D_GetTexEnv(1);
		C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT, GPU_PREVIOUS_BUFFER, GPU_PREVIOUS);
		C3D_TexEnvFunc(env, C3D_RGB, GPU_INTERPOLATE);
		env->color = (env->color & 0xff000000) | light_tint;
		env = C3D_GetTexEnv(2);
		C3D_TexEnvSrc(env, C3D_RGB, GPU_PREVIOUS, GPU_TEXTURE0);
		C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
	}
	C3D_TexEnvBufUpdate(C3D_RGB, mapped ? 0 : (s.update >> 8) & 15);
	C3D_TexEnvBufUpdate(C3D_Alpha, (s.update >> 12) & 15);
	uint32_t buffer = s.buffer;
	if (mapped) {
		unsigned red = (light_tint & 255) * 182 / 255;
		unsigned green = ((light_tint >> 8) & 255) * 198 / 255;
		unsigned blue = ((light_tint >> 16) & 255) * 216 / 255;
		buffer = (buffer & 0xff000000) | red | (green << 8) | (blue << 16);
	}
	C3D_TexEnvBufColor(buffer);
	const bool blend = (s.flags & BLEND) && !hull;
	C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, blend ? GPU_SRC_ALPHA : GPU_ONE,
			blend ? GPU_ONE_MINUS_SRC_ALPHA : GPU_ZERO, GPU_ONE, GPU_ZERO);
	C3D_AlphaTest(s.alpha & 1, (GPU_TESTFUNC)((s.alpha >> 4) & 7), (s.alpha >> 8) & 255);
}

// The smoke shader uses the three corners as emission points. Expand the
// skinned positions into facing quads before the stencil test. Vertex alpha
// selects the phase of the eight-cell grayscale sheet.
static void emit(int first, unsigned count, float angle, float height, float offset, C3D_Tex *map) {
	const float co = cosf(angle), si = sinf(angle);
	const float x = camRight * co + camSin * si;
	const float z = camRight * si - camSin * co;
	const int start = cursor3d;
	uniform(locUV, 1, 1, 0, 0);
	for (unsigned i = 0; i < count && cursor3d + 6 <= vertexLimit; ++i) {
		const WorldVertex &v = stream[first + i];
		float cycle = (v.rgba >> 24) / 256.f - offset;
		cycle -= floorf(cycle);
		float radius = height * (.11f + .12f * cycle) * (v.rgba & 255) / 255.f;
		float u = floorf(cycle * 8) * .125f;
		static constexpr int indices[] = { 0, 1, 2, 0, 2, 3 };
		for (int corner : indices) {
			float dx = (corner == 1 || corner == 2) ? radius : -radius;
			float dy = corner >= 2 ? radius : -radius;
			Point p = pt(v.p.x + x * dx + z * camElev * dy,
					v.p.y + camCos * dy, v.p.z + z * dx - x * camElev * dy);
			vertex(p, u + (dx > 0 ? .123f : .002f), dy > 0 ? .99f : .01f, v.rgba);
		}
	}
	draw(start, cursor3d - start, map);
}

static bool render(int id, int start, unsigned slot, float sample, bool shiny,
		float x, float y, float z, float angle, float size) {
	const View &view = active[id]->view;
	Offset offset[3 * MAX_SURFACES];
	const uint32_t visible = view.evaluate(slot ? slot : PET_IDLE, sample, offset);
	bool painted = art[id].custom == ART_PAINTED;
	bool haze = false;
	for (unsigned i = 0; i < view.h->surfaces; ++i) {
		if ((visible & (1u << i)) && (view.surfaces[i].flags & (BLEND | EFFECT)) == (BLEND | EFFECT)) {
			haze = true;
		}
	}
	float distance = view_depth(x, y + size * meshes[id].height * .5f, z);
	bool outline = painted && distance > .2f && size > .05f;
	float amount = outline ? fminf(.022f, 1.5f * distance / (120.f * cameraLens * size)) / 127 : 0;
	// Opaque surfaces, transparent overlays, then the expanded back faces.
	// Never outline an iris or a stencil proxy.
	for (int pass = 0; pass < (outline ? 3 : 2); ++pass) {
		bool hull = pass == 2;
		int base = start;
		for (unsigned i = 0; i < view.h->surfaces; ++i) {
			const Surface &s = view.surfaces[i];
			int first = base;
			base += s.count;
			bool effect = s.flags & EFFECT;
			// Do not paint an untextured clipping volume as a white box.
			if (!(visible & (1u << i)) || !s.unit[0].image) {
				continue;
			}
			bool overlay_pass = s.flags & (EFFECT | BLEND | IRIS);
			if (hull ? overlay_pass : overlay_pass != (pass == 1)) {
				continue;
			}
			C3D_Tex *maps[3];
			for (unsigned j = 0; j < 3; ++j) {
				const Unit &u = s.unit[j];
				const Offset &t = offset[3 * i + j];
				float drift = haze && effect ? ((frame % 192) / 192.f) : 0;
				uniform(locUV + j, u.sx, u.sy, -u.sx * t.u + (j == 0 ? drift : 0),
						-u.sy * t.v - (j == 1 ? drift : 0));
				maps[j] = texture_for(id, u, shiny);
				if (!maps[j]) {
					reset();
					return false;
				}
			}
			for (int j = 1; j < 3; ++j) {
				C3D_TexBind(j, maps[j]);
			}
			const bool native = !hull && (s.flags & REFLECTION) && light_tint == 0xffffff;
			combine(s, hull, native ? &active[id]->tables[i] : nullptr);
			uint32_t stencil = hull ? 0 : s.stencil;
			GPU_TESTFUNC test = (GPU_TESTFUNC)((stencil >> 4) & 7);
			bool core = effect && (stencil & 1) && test == GPU_ALWAYS;
			if (haze && !hull) {
				// The outer volume encloses the face. Reserve the high stencil
				// bit for the opaque silhouette and keep the cloud outside it.
				int ref = (stencil >> 16) & 127;
				if (!effect) {
					C3D_StencilTest(true, GPU_ALWAYS, 128, 255, 255);
				} else if (core) {
					C3D_StencilTest(true, GPU_EQUAL, ref, 128, 255);
				} else {
					C3D_StencilTest(true, GPU_EQUAL, ref, 255, 0);
					// Use the moving color maps for translucent smoke in the
					// absence of the original geometry shader's color inputs.
					C3D_TexEnv *env = C3D_GetTexEnv(0);
					C3D_TexEnvInit(env);
					C3D_TexEnvColor(env, s.stages[0][3]);
					C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT);
					C3D_TexEnvSrc(env, C3D_Alpha, GPU_TEXTURE0, GPU_TEXTURE1);
					C3D_TexEnvOpAlpha(env, GPU_TEVOP_A_SRC_R, GPU_TEVOP_A_SRC_R);
					C3D_TexEnvFunc(env, C3D_Alpha, GPU_ADD);
					for (int j = 1; j < 6; ++j) {
						C3D_SetTexEnv(j, nullptr);
					}
					env = C3D_GetTexEnv(1);
					C3D_TexEnvColor(env, s.stages[1][3]);
					C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT, GPU_PREVIOUS, GPU_TEXTURE0);
					C3D_TexEnvFunc(env, C3D_RGB, GPU_INTERPOLATE);
					C3D_TexEnvSrc(env, C3D_Alpha, GPU_PREVIOUS, GPU_TEXTURE2);
					C3D_TexEnvOpAlpha(env, GPU_TEVOP_A_SRC_ALPHA, GPU_TEVOP_A_ONE_MINUS_SRC_R);
					C3D_TexEnvFunc(env, C3D_Alpha, GPU_MODULATE);
				}
			} else {
				C3D_StencilTest(stencil & 1, test, (stencil >> 16) & 255, stencil >> 24, (stencil >> 8) & 255);
			}
			C3D_StencilOp(GPU_STENCIL_KEEP, GPU_STENCIL_KEEP, GPU_STENCIL_REPLACE);
			C3D_DepthTest(true, overlay_pass ? GPU_GEQUAL : GPU_GREATER,
					core ? (GPU_WRITEMASK)0 : (s.flags & DEPTH_WRITE) ? GPU_WRITE_ALL
																	  : GPU_WRITE_COLOR);
			C3D_CullFace(hull ? GPU_CULL_BACK_CCW : (s.flags & CULL) ? GPU_CULL_FRONT_CCW
																	 : GPU_CULL_NONE);
			if (hull) {
				uniform(locPaint, amount, -128 * amount, 0, .092f);
			} else if (painted && !effect) {
				uniform(locPaint, 0, 0, 0, 1);
			} else {
				uniform(locPaint, 0, 0, 1.f / 255, 0);
			}
			const bool mapped = !hull && (s.flags & BIND_NORMAL);
			const Mesh &mesh = meshes[id];
			surface_light(!hull && !effect && (mesh.normals || mapped), mapped);
			if (mesh.indices || (mapped && mesh.normals && start != mesh.start)) {
				// Keep each deformed corner paired with its bind normal.
				// Indices are relative to the whole pose, even for a
				// surface that starts partway through the triangle list.
				int base_corner = mesh.indices ? 0 : first - start;
				C3D_BufInfo pair;
				BufInfo_Init(&pair);
				BufInfo_Add(&pair, stream + start + base_corner, sizeof(WorldVertex), 3, 0x210);
				BufInfo_Add(&pair, &stream[mesh.start + base_corner].rgba, sizeof(WorldVertex), 1, 3);
				C3D_SetBufInfo(&pair);
				if (mesh.indices) {
					C3D_TexBind(0, maps[0]);
					C3D_DrawElements(GPU_TRIANGLES, s.count, C3D_UNSIGNED_SHORT, mesh.indices + (first - start));
				} else {
					draw(0, s.count, maps[0]);
				}
				C3D_SetBufInfo(&default_stream);
			} else if (core && s.alpha == 0x3361 && !s.unit[1].image) {
				float time = haze ? -(frame % 48) / 48.f : offset[3 * i].u;
				emit(first, s.count, angle, meshes[id].height, time, maps[0]);
			} else {
				draw(first, s.count, maps[0]);
			}
		}
	}
	reset();
	return true;
}
} // namespace Battler
#endif // BATTLER_RENDER_H
