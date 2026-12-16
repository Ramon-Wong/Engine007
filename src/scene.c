#include "functions.h"

#include <math.h>
#include <string.h>
#include <libxml/parser.h>
#include <libxml/tree.h>


/* ---------- xml helpers ---------- */

static int is_element(xmlNode *n, const char *name) {
	return n->type == XML_ELEMENT_NODE && xmlStrEqual(n->name, (const xmlChar *)name);
}


static xmlNode *child(xmlNode *parent, const char *name) {
	for (xmlNode *n = parent->children; n; n = n->next) {
		if (is_element(n, name))
			return n;
	}
	return NULL;
}


static size_t count_children(xmlNode *parent, const char *name) {
	size_t count = 0;
	for (xmlNode *n = parent->children; n; n = n->next) {
		if (is_element(n, name))
			count++;
	}
	return count;
}


/* Reads a float attribute. Returns 1 if set, 0 if missing or invalid
 * (invalid values warn and leave *out untouched). */
static int attr_float(xmlNode *node, const char *name, float *out) {
	xmlChar *val = xmlGetProp(node, (const xmlChar *)name);
	if (!val)
		return 0;

	char *end = NULL;
	float f = strtof((const char *)val, &end);
	if (end == (char *)val || *end != '\0') {
		fprintf(stderr, "scene: <%s %s=\"%s\"> is not a number, keeping default\n",
		        (const char *)node->name, name, (const char *)val);
		xmlFree(val);
		return 0;
	}

	*out = f;
	xmlFree(val);
	return 1;
}


/* Copies a string attribute into out. Returns 1 if set, 0 if missing or too long
 * (too long warns and leaves out untouched). */
static int attr_string(xmlNode *node, const char *name, char *out, size_t size) {
	xmlChar *val = xmlGetProp(node, (const xmlChar *)name);
	if (!val)
		return 0;

	size_t len = strlen((const char *)val);
	if (len >= size) {
		fprintf(stderr, "scene: <%s %s=\"...\"> is too long, ignoring\n",
		        (const char *)node->name, name);
		xmlFree(val);
		return 0;
	}

	memcpy(out, val, len + 1);
	xmlFree(val);
	return 1;
}


/* Reads <name x=".." y=".." z=".."/> under parent. Missing parts keep their defaults in v. */
static void child_vec3(xmlNode *parent, const char *name, vec3 v) {
	xmlNode *node = child(parent, name);
	if (!node)
		return;
	attr_float(node, "x", &v[0]);
	attr_float(node, "y", &v[1]);
	attr_float(node, "z", &v[2]);
}


/* ---------- defaults ---------- */

static void camera_defaults(Camera *cam) {
	glm_vec3_copy((vec3){0.0f, 0.0f, 3.5f}, cam->eye);
	glm_vec3_copy((vec3){0.0f, 0.0f, 0.0f}, cam->target);
	glm_vec3_copy((vec3){0.0f, 1.0f, 0.0f}, cam->up);
	cam->fov        = 45.0f;
	cam->near_plane = 0.1f;
	cam->far_plane  = 100.0f;
}


static void object_defaults(SceneObject *obj) {
	obj->shader = 0;
	glm_vec3_zero(obj->position);
	glm_vec3_one(obj->scale);
	glm_vec3_zero(obj->spin_rate);
	glm_vec3_zero(obj->angle);
}


/* ---------- parsing ---------- */

static void parse_camera(xmlNode *node, Camera *cam) {
	attr_float(node, "fov",  &cam->fov);
	attr_float(node, "near", &cam->near_plane);
	attr_float(node, "far",  &cam->far_plane);

	child_vec3(node, "eye",    cam->eye);
	child_vec3(node, "target", cam->target);
	child_vec3(node, "up",     cam->up);

	if (cam->fov <= 0.0f || cam->fov >= 180.0f ||
	    cam->near_plane <= 0.0f || cam->far_plane <= cam->near_plane) {
		fprintf(stderr, "scene: invalid camera fov/near/far, using defaults\n");
		camera_defaults(cam);
	}
}


/* Builds every <shader> under <shaders>. Entries that are incomplete or fail to
 * compile are skipped with a warning; the caller checks shader_count afterwards. */
static void parse_shaders(xmlNode *root, Scene *scene) {
	xmlNode *group = child(root, "shaders");
	if (!group) {
		fprintf(stderr, "scene: no <shaders> element\n");
		return;
	}

	size_t cap = count_children(group, "shader");
	if (cap == 0)
		return;

	scene->shaders = calloc(cap, sizeof(ShaderEntry));
	if (!scene->shaders) {
		fprintf(stderr, "scene: out of memory\n");
		return;
	}

	for (xmlNode *n = group->children; n; n = n->next) {
		if (!is_element(n, "shader"))
			continue;

		ShaderEntry *e = &scene->shaders[scene->shader_count];
		char vs_rel[PATH_MAX], fs_rel[PATH_MAX], vs[PATH_MAX], fs[PATH_MAX];

		if (!attr_string(n, "name",     e->name, sizeof(e->name)) ||
		    !attr_string(n, "vertex",   vs_rel,  sizeof(vs_rel))  ||
		    !attr_string(n, "fragment", fs_rel,  sizeof(fs_rel))) {
			fprintf(stderr, "scene: <shader> needs name, vertex and fragment attributes, skipping\n");
			continue;
		}

		if (!asset_path(vs_rel, vs, sizeof(vs)) || !asset_path(fs_rel, fs, sizeof(fs))) {
			fprintf(stderr, "scene: failed to resolve paths for shader \"%s\", skipping\n", e->name);
			continue;
		}

		GLuint prog = shader_create_program(vs, fs);
		if (!prog) {
			fprintf(stderr, "scene: shader \"%s\" failed to build, skipping\n", e->name);
			continue;
		}

		e->program   = prog;
		e->loc_model = glGetUniformLocation(prog, "uModel");
		e->loc_view  = glGetUniformLocation(prog, "uView");
		e->loc_proj  = glGetUniformLocation(prog, "uProj");
		scene->shader_count++;
	}
}


/* Resolves an object's shader="name" attribute to an index. Falls back to the
 * first shader with a warning if it is missing or unknown. */
static size_t parse_object_shader(xmlNode *node, const Scene *scene) {
	char name[sizeof(((ShaderEntry *)0)->name)];

	if (!attr_string(node, "shader", name, sizeof(name))) {
		if (scene->shader_count > 1)
			fprintf(stderr, "scene: <object> has no shader attribute, using \"%s\"\n",
			        scene->shaders[0].name);
		return 0;
	}

	for (size_t i = 0; i < scene->shader_count; i++) {
		if (strcmp(scene->shaders[i].name, name) == 0)
			return i;
	}

	fprintf(stderr, "scene: unknown shader \"%s\", using \"%s\"\n", name, scene->shaders[0].name);
	return 0;
}


/* Builds the model for an <object> from its type: "cube" or "gltf" (needs src="...").
 * Returns 1 on success; on failure warns and returns 0 with *out left empty. */
static int parse_object_model(xmlNode *node, Model *out) {
	*out = (Model){0};

	char type[32];
	if (!attr_string(node, "type", type, sizeof(type))) {
		fprintf(stderr, "scene: <object> has no type, skipping\n");
		return 0;
	}

	if (strcmp(type, "cube") == 0) {
		*out = model_from_mesh(shape_create_cube());
		return out->count > 0;
	}

	if (strcmp(type, "gltf") == 0) {
		char rel[PATH_MAX], path[PATH_MAX];
		if (!attr_string(node, "src", rel, sizeof(rel))) {
			fprintf(stderr, "scene: gltf object needs a src attribute, skipping\n");
			return 0;
		}
		if (!asset_path(rel, path, sizeof(path))) {
			fprintf(stderr, "scene: failed to resolve path \"%s\", skipping\n", rel);
			return 0;
		}
		if (!model_load_glb(path, out)) {
			fprintf(stderr, "scene: could not load model \"%s\", skipping\n", rel);
			return 0;
		}
		return 1;
	}

	fprintf(stderr, "scene: unknown object type \"%s\", skipping\n", type);
	return 0;
}


int scene_load(const char *path, Scene *scene) {
	LIBXML_TEST_VERSION

	*scene = (Scene){0};
	camera_defaults(&scene->camera);

	xmlDoc *doc = xmlReadFile(path, NULL, XML_PARSE_NOBLANKS | XML_PARSE_NONET);
	if (!doc) {
		fprintf(stderr, "scene: failed to parse %s\n", path);
		return 0;
	}

	xmlNode *root = xmlDocGetRootElement(doc);
	if (!root || !xmlStrEqual(root->name, (const xmlChar *)"scene")) {
		fprintf(stderr, "scene: %s has no <scene> root element\n", path);
		xmlFreeDoc(doc);
		return 0;
	}

	/* shaders first: objects refer to them by name */
	parse_shaders(root, scene);
	if (scene->shader_count == 0) {
		fprintf(stderr, "scene: no usable shaders, cannot render\n");
		scene_destroy(scene);
		xmlFreeDoc(doc);
		return 0;
	}

	xmlNode *cam_node = child(root, "camera");
	if (cam_node)
		parse_camera(cam_node, &scene->camera);
	else
		fprintf(stderr, "scene: no <camera>, using defaults\n");

	/* count objects so we can allocate once */
	size_t cap = count_children(root, "object");
	if (cap > 0) {
		scene->objects = calloc(cap, sizeof(SceneObject));
		if (!scene->objects) {
			fprintf(stderr, "scene: out of memory\n");
			scene_destroy(scene);
			xmlFreeDoc(doc);
			return 0;
		}
	}

	for (xmlNode *n = root->children; n; n = n->next) {
		if (!is_element(n, "object"))
			continue;

		SceneObject *obj = &scene->objects[scene->object_count];
		object_defaults(obj);
		if (!parse_object_model(n, &obj->model))
			continue;
		obj->shader = parse_object_shader(n, scene);
		child_vec3(n, "position", obj->position);
		child_vec3(n, "scale",    obj->scale);
		child_vec3(n, "spin",     obj->spin_rate);   /* deg/sec */

		scene->object_count++;
	}

	xmlFreeDoc(doc);
	printf("scene: loaded %s (%zu shader%s, %zu object%s)\n", path,
	       scene->shader_count, scene->shader_count == 1 ? "" : "s",
	       scene->object_count, scene->object_count == 1 ? "" : "s");
	return 1;
}


void scene_destroy(Scene *scene) {
	for (size_t i = 0; i < scene->object_count; i++)
		model_destroy(&scene->objects[i].model);
	free(scene->objects);

	for (size_t i = 0; i < scene->shader_count; i++)
		glDeleteProgram(scene->shaders[i].program);
	free(scene->shaders);

	*scene = (Scene){0};
}


void scene_shutdown(void) {
	xmlCleanupParser();
}


/* ---------- runtime ---------- */

void scene_update(Scene *scene, float dt) {
	for (size_t i = 0; i < scene->object_count; i++) {
		SceneObject *o = &scene->objects[i];
		for (int a = 0; a < 3; a++)
			o->angle[a] = fmodf(o->angle[a] + o->spin_rate[a] * dt, 360.0f);
	}
}


void scene_draw(Scene *scene, float aspect) {
	mat4 view, proj;
	camera_view(&scene->camera, view);
	camera_projection(&scene->camera, aspect, proj);

	size_t bound = (size_t)-1;   /* no shader bound yet */

	for (size_t i = 0; i < scene->object_count; i++) {
		SceneObject *o = &scene->objects[i];
		ShaderEntry *sh = &scene->shaders[o->shader];

		/* view/proj are per-program uniforms: upload only when the shader changes */
		if (o->shader != bound) {
			glUseProgram(sh->program);
			glUniformMatrix4fv(sh->loc_view, 1, GL_FALSE, (const float *)view);
			glUniformMatrix4fv(sh->loc_proj, 1, GL_FALSE, (const float *)proj);
			bound = o->shader;
		}

		mat4 object_matrix;
		object_model(o, object_matrix);

		/* final model matrix = object transform (from XML) * the primitive's baked node transform */
		for (size_t p = 0; p < o->model.count; p++) {
			mat4 local, world;
			glm_mat4_make(o->model.prims[p].transform, local);
			glm_mat4_mul(object_matrix, local, world);
			glUniformMatrix4fv(sh->loc_model, 1, GL_FALSE, (const float *)world);
			mesh_draw(&o->model.prims[p].mesh);
		}
	}
}


void camera_view(Camera *cam, mat4 out) {
	glm_lookat(cam->eye, cam->target, cam->up, out);
}


void camera_projection(Camera *cam, float aspect, mat4 out) {
	glm_perspective(glm_rad(cam->fov), aspect, cam->near_plane, cam->far_plane, out);
}


void object_model(SceneObject *obj, mat4 out) {
	glm_mat4_identity(out);
	glm_translate(out, obj->position);
	glm_rotate(out, glm_rad(obj->angle[0]), (vec3){1.0f, 0.0f, 0.0f});
	glm_rotate(out, glm_rad(obj->angle[1]), (vec3){0.0f, 1.0f, 0.0f});
	glm_rotate(out, glm_rad(obj->angle[2]), (vec3){0.0f, 0.0f, 1.0f});
	glm_scale(out, obj->scale);
}