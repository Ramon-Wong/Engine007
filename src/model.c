/* The single-header libraries get their implementation here, and only here. */
#define STB_IMAGE_IMPLEMENTATION
#define CGLTF_IMPLEMENTATION

#include "functions.h"
#include "cgltf.h"

#include <stdint.h>
#include <string.h>

#define VERTEX_FLOATS   8       /* position(3) + normal(3) + uv(2) */
#define MAX_NODE_DEPTH  64


/* ---------- Model helpers ---------- */

Model model_from_mesh(Mesh mesh) {
	Model model = {0};

	model.prims = calloc(1, sizeof(Primitive));
	if (!model.prims) {
		fprintf(stderr, "model: out of memory\n");
		mesh_destroy(&mesh);
		return model;
	}

	model.prims[0].mesh = mesh;
	mat4 id;
	glm_mat4_identity(id);
	memcpy(model.prims[0].transform, id, sizeof(model.prims[0].transform));
	model.count = 1;
	return model;
}


void model_destroy(Model *model) {
	for (size_t i = 0; i < model->count; i++)
		mesh_destroy(&model->prims[i].mesh);
	free(model->prims);
	*model = (Model){0};
}


/* ---------- GPU upload ---------- */

/* Interleaved position + normal + uv, locations 0, 1, 2. */
static Mesh upload_mesh(const float *verts, size_t vertex_count,
                        const uint32_t *indices, size_t index_count) {
	Mesh mesh = {0};
	mesh.index_count = (GLsizei)index_count;

	glGenVertexArrays(1, &mesh.vao);
	glGenBuffers(1, &mesh.vbo);
	glGenBuffers(1, &mesh.ebo);

	glBindVertexArray(mesh.vao);

	glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertex_count * VERTEX_FLOATS * sizeof(float)),
	             verts, GL_STATIC_DRAW);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(index_count * sizeof(uint32_t)),
	             indices, GL_STATIC_DRAW);

	GLsizei stride = VERTEX_FLOATS * sizeof(float);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void *)(6 * sizeof(float)));
	glEnableVertexAttribArray(2);

	glBindVertexArray(0);
	return mesh;
}


/* ---------- one glTF primitive -> one Mesh ---------- */

static int build_primitive(const cgltf_primitive *prim, Mesh *out) {
	if (prim->type != cgltf_primitive_type_triangles) {
		fprintf(stderr, "model: skipping primitive that is not a triangle list\n");
		return 0;
	}

	const cgltf_accessor *pos = NULL, *nrm = NULL, *uv = NULL;
	for (cgltf_size i = 0; i < prim->attributes_count; i++) {
		const cgltf_attribute *a = &prim->attributes[i];
		if (a->index != 0)
			continue;
		if (a->type == cgltf_attribute_type_position)      pos = a->data;
		else if (a->type == cgltf_attribute_type_normal)   nrm = a->data;
		else if (a->type == cgltf_attribute_type_texcoord) uv  = a->data;
	}

	if (!pos || pos->type != cgltf_type_vec3 || pos->count == 0) {
		fprintf(stderr, "model: skipping primitive without usable POSITION data\n");
		return 0;
	}

	size_t vc = (size_t)pos->count;
	if (nrm && (nrm->type != cgltf_type_vec3 || nrm->count != vc))
		nrm = NULL;
	if (uv && (uv->type != cgltf_type_vec2 || uv->count != vc))
		uv = NULL;

	size_t ic = prim->indices ? (size_t)prim->indices->count : vc;
	if (ic == 0 || ic % 3 != 0) {
		fprintf(stderr, "model: skipping primitive with bad index count (%zu)\n", ic);
		return 0;
	}

	float    *p = malloc(vc * 3 * sizeof(float));
	float    *n = nrm ? malloc(vc * 3 * sizeof(float)) : NULL;
	float    *t = uv  ? malloc(vc * 2 * sizeof(float)) : NULL;
	uint32_t *idx = malloc(ic * sizeof(uint32_t));
	float    *verts = NULL;
	uint32_t *flat_idx = NULL;
	int ok = 0;

	if (!p || (nrm && !n) || (uv && !t) || !idx) {
		fprintf(stderr, "model: out of memory\n");
		goto done;
	}

	if (cgltf_accessor_unpack_floats(pos, p, vc * 3) != vc * 3 ||
	    (n && cgltf_accessor_unpack_floats(nrm, n, vc * 3) != vc * 3) ||
	    (t && cgltf_accessor_unpack_floats(uv,  t, vc * 2) != vc * 2)) {
		fprintf(stderr, "model: failed to read vertex attributes\n");
		goto done;
	}

	for (size_t i = 0; i < ic; i++) {
		size_t v = prim->indices ? (size_t)cgltf_accessor_read_index(prim->indices, (cgltf_size)i) : i;
		if (v >= vc) {
			fprintf(stderr, "model: skipping primitive with out-of-range index\n");
			goto done;
		}
		idx[i] = (uint32_t)v;
	}

	if (n) {
		/* normals supplied: interleave per vertex, keep the original indices */
		verts = malloc(vc * VERTEX_FLOATS * sizeof(float));
		if (!verts) {
			fprintf(stderr, "model: out of memory\n");
			goto done;
		}
		for (size_t v = 0; v < vc; v++) {
			float *dst = verts + v * VERTEX_FLOATS;
			memcpy(dst,     p + v * 3, 3 * sizeof(float));
			memcpy(dst + 3, n + v * 3, 3 * sizeof(float));
			dst[6] = t ? t[v * 2]     : 0.0f;
			dst[7] = t ? t[v * 2 + 1] : 0.0f;
		}
		*out = upload_mesh(verts, vc, idx, ic);
	} else {
		/* no normals: un-index and give each triangle a flat normal */
		verts    = malloc(ic * VERTEX_FLOATS * sizeof(float));
		flat_idx = malloc(ic * sizeof(uint32_t));
		if (!verts || !flat_idx) {
			fprintf(stderr, "model: out of memory\n");
			goto done;
		}
		for (size_t tri = 0; tri < ic; tri += 3) {
			float *a = p + idx[tri]     * 3;
			float *b = p + idx[tri + 1] * 3;
			float *c = p + idx[tri + 2] * 3;

			vec3 ab, ac, normal;
			glm_vec3_sub(b, a, ab);
			glm_vec3_sub(c, a, ac);
			glm_vec3_cross(ab, ac, normal);
			glm_vec3_normalize(normal);

			for (size_t k = 0; k < 3; k++) {
				size_t src = idx[tri + k];
				float *dst = verts + (tri + k) * VERTEX_FLOATS;
				memcpy(dst,     p + src * 3, 3 * sizeof(float));
				memcpy(dst + 3, normal,      3 * sizeof(float));
				dst[6] = t ? t[src * 2]     : 0.0f;
				dst[7] = t ? t[src * 2 + 1] : 0.0f;
				flat_idx[tri + k] = (uint32_t)(tri + k);
			}
		}
		*out = upload_mesh(verts, ic, flat_idx, ic);
	}
	ok = 1;

done:
	free(p);
	free(n);
	free(t);
	free(idx);
	free(verts);
	free(flat_idx);
	return ok;
}


/* ---------- scene graph walk ---------- */

typedef struct {
	Primitive *items;
	size_t     count;
	size_t     cap;
} PrimList;


static int primlist_push(PrimList *list, Mesh mesh, const float *world) {
	if (list->count == list->cap) {
		size_t new_cap = list->cap ? list->cap * 2 : 8;
		Primitive *grown = realloc(list->items, new_cap * sizeof(Primitive));
		if (!grown)
			return 0;
		list->items = grown;
		list->cap = new_cap;
	}

	Primitive *p = &list->items[list->count++];
	p->mesh = mesh;
	memcpy(p->transform, world, sizeof(p->transform));
	return 1;
}


/* Collects every primitive under node, with its node's world matrix baked in. */
static void visit_node(const cgltf_node *node, PrimList *list, int depth) {
	if (depth > MAX_NODE_DEPTH) {
		fprintf(stderr, "model: node hierarchy too deep, ignoring the rest\n");
		return;
	}

	if (node->mesh) {
		float world[16];
		cgltf_node_transform_world(node, world);   /* column-major, same as cglm */

		for (cgltf_size i = 0; i < node->mesh->primitives_count; i++) {
			Mesh mesh;
			if (!build_primitive(&node->mesh->primitives[i], &mesh))
				continue;
			if (!primlist_push(list, mesh, world)) {
				fprintf(stderr, "model: out of memory\n");
				mesh_destroy(&mesh);
			}
		}
	}

	for (cgltf_size i = 0; i < node->children_count; i++)
		visit_node(node->children[i], list, depth + 1);
}


/* ---------- public loader ---------- */

int model_load_glb(const char *path, Model *out) {
	*out = (Model){0};

	cgltf_options options = {0};
	cgltf_data *data = NULL;

	cgltf_result res = cgltf_parse_file(&options, path, &data);
	if (res != cgltf_result_success) {
		fprintf(stderr, "model: failed to parse %s (cgltf error %d)\n", path, (int)res);
		return 0;
	}

	res = cgltf_load_buffers(&options, data, path);
	if (res != cgltf_result_success) {
		fprintf(stderr, "model: failed to load buffers for %s (cgltf error %d)\n", path, (int)res);
		cgltf_free(data);
		return 0;
	}

	/* we index into accessors ourselves, so make sure the file is consistent first */
	res = cgltf_validate(data);
	if (res != cgltf_result_success) {
		fprintf(stderr, "model: %s failed validation (cgltf error %d)\n", path, (int)res);
		cgltf_free(data);
		return 0;
	}

	PrimList list = {0};

	const cgltf_scene *scene = data->scene;
	if (!scene && data->scenes_count > 0)
		scene = &data->scenes[0];

	if (scene) {
		for (cgltf_size i = 0; i < scene->nodes_count; i++)
			visit_node(scene->nodes[i], &list, 0);
	} else {
		/* no scene defined: walk every root node */
		for (cgltf_size i = 0; i < data->nodes_count; i++) {
			if (!data->nodes[i].parent)
				visit_node(&data->nodes[i], &list, 0);
		}
	}

	cgltf_free(data);   /* everything we need is already in GPU buffers */

	if (list.count == 0) {
		fprintf(stderr, "model: %s contains no drawable triangle meshes\n", path);
		free(list.items);
		return 0;
	}

	out->prims = list.items;
	out->count = list.count;
	printf("model: loaded %s (%zu primitive%s)\n", path, out->count, out->count == 1 ? "" : "s");
	return 1;
}