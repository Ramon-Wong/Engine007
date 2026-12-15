#include "functions.h"

#include <math.h>
#include <string.h>
#include <libxml/parser.h>
#include <libxml/tree.h>


/* ---------- xml helpers ---------- */

static xmlNode *child(xmlNode *parent, const char *name) {
	for (xmlNode *n = parent->children; n; n = n->next) {
		if (n->type == XML_ELEMENT_NODE && xmlStrEqual(n->name, (const xmlChar *)name))
			return n;
	}
	return NULL;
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

	if (strlen((const char *)val) >= size) {
		fprintf(stderr, "scene: <%s %s=\"...\"> is too long, keeping default\n",
		        (const char *)node->name, name);
		xmlFree(val);
		return 0;
	}

	memcpy(out, val, strlen((const char *)val) + 1);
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


int scene_load(const char *path, Scene *scene) {
	LIBXML_TEST_VERSION

	*scene = (Scene){0};
	camera_defaults(&scene->camera);
	snprintf(scene->vertex_shader,   sizeof(scene->vertex_shader),   "shaders/vCube.glsl");
	snprintf(scene->fragment_shader, sizeof(scene->fragment_shader), "shaders/fCube.glsl");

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

	xmlNode *cam_node = child(root, "camera");
	if (cam_node)
		parse_camera(cam_node, &scene->camera);
	else
		fprintf(stderr, "scene: no <camera>, using defaults\n");

	xmlNode *shader_node = child(root, "shader");
	if (shader_node) {
		attr_string(shader_node, "vertex",   scene->vertex_shader,   sizeof(scene->vertex_shader));
		attr_string(shader_node, "fragment", scene->fragment_shader, sizeof(scene->fragment_shader));
	} else {
		fprintf(stderr, "scene: no <shader>, using default shader paths\n");
	}

	/* count objects so we can allocate once */
	size_t cap = 0;
	for (xmlNode *n = root->children; n; n = n->next) {
		if (n->type == XML_ELEMENT_NODE && xmlStrEqual(n->name, (const xmlChar *)"object"))
			cap++;
	}

	if (cap > 0) {
		scene->objects = calloc(cap, sizeof(SceneObject));
		if (!scene->objects) {
			fprintf(stderr, "scene: out of memory\n");
			xmlFreeDoc(doc);
			return 0;
		}
	}

	for (xmlNode *n = root->children; n; n = n->next) {
		if (n->type != XML_ELEMENT_NODE || !xmlStrEqual(n->name, (const xmlChar *)"object"))
			continue;

		xmlChar *type = xmlGetProp(n, (const xmlChar *)"type");
		if (!type || strcmp((const char *)type, "cube") != 0) {
			fprintf(stderr, "scene: unknown object type \"%s\", skipping\n",
			        type ? (const char *)type : "(missing)");
			xmlFree(type);
			continue;
		}
		xmlFree(type);

		SceneObject *obj = &scene->objects[scene->object_count];
		object_defaults(obj);
		child_vec3(n, "position", obj->position);
		child_vec3(n, "scale",    obj->scale);
		child_vec3(n, "spin",     obj->spin_rate);   /* deg/sec */

		obj->mesh = shape_create_cube();
		scene->object_count++;
	}

	xmlFreeDoc(doc);
	printf("scene: loaded %s (%zu object%s)\n", path, scene->object_count,
	       scene->object_count == 1 ? "" : "s");
	return 1;
}


void scene_destroy(Scene *scene) {
	for (size_t i = 0; i < scene->object_count; i++)
		mesh_destroy(&scene->objects[i].mesh);
	free(scene->objects);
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