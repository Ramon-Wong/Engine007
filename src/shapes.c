#include  "functions.h"


static const float cube_vertices[] = {
	/* +X */
	 0.5f,-0.5f,-0.5f,  1, 0, 0,
	 0.5f, 0.5f,-0.5f,  1, 0, 0,
	 0.5f, 0.5f, 0.5f,  1, 0, 0,
	 0.5f,-0.5f, 0.5f,  1, 0, 0,
	/* -X */
	-0.5f,-0.5f, 0.5f, -1, 0, 0,
	-0.5f, 0.5f, 0.5f, -1, 0, 0,
	-0.5f, 0.5f,-0.5f, -1, 0, 0,
	-0.5f,-0.5f,-0.5f, -1, 0, 0,
	/* +Y */
	-0.5f, 0.5f,-0.5f,  0, 1, 0,
	-0.5f, 0.5f, 0.5f,  0, 1, 0,
	 0.5f, 0.5f, 0.5f,  0, 1, 0,
	 0.5f, 0.5f,-0.5f,  0, 1, 0,
	/* -Y */
	-0.5f,-0.5f, 0.5f,  0,-1, 0,
	-0.5f,-0.5f,-0.5f,  0,-1, 0,
	 0.5f,-0.5f,-0.5f,  0,-1, 0,
	 0.5f,-0.5f, 0.5f,  0,-1, 0,
	/* +Z */
	-0.5f,-0.5f, 0.5f,  0, 0, 1,
	 0.5f,-0.5f, 0.5f,  0, 0, 1,
	 0.5f, 0.5f, 0.5f,  0, 0, 1,
	-0.5f, 0.5f, 0.5f,  0, 0, 1,
	/* -Z */
	 0.5f,-0.5f,-0.5f,  0, 0,-1,
	-0.5f,-0.5f,-0.5f,  0, 0,-1,
	-0.5f, 0.5f,-0.5f,  0, 0,-1,
	 0.5f, 0.5f,-0.5f,  0, 0,-1,
};

static const unsigned int cube_indices[] = {
	 0, 1, 2,   0, 2, 3,
	 4, 5, 6,   4, 6, 7,
	 8, 9,10,   8,10,11,
	12,13,14,  12,14,15,
	16,17,18,  16,18,19,
	20,21,22,  20,22,23,
};

Mesh shape_create_cube(void) {
	Mesh mesh = {0};
	mesh.index_count = (GLsizei)(sizeof(cube_indices) / sizeof(cube_indices[0]));

	glGenVertexArrays(1, &mesh.vao);
	glGenBuffers(1, &mesh.vbo);
	glGenBuffers(1, &mesh.ebo);

	glBindVertexArray(mesh.vao);

	glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(cube_vertices), cube_vertices, GL_STATIC_DRAW);

	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(cube_indices), cube_indices, GL_STATIC_DRAW);

	GLsizei stride = 6 * sizeof(float);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void *)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void *)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);

	glBindVertexArray(0);
	return mesh;
}


void mesh_draw(const Mesh *mesh) {
	glBindVertexArray(mesh->vao);
	glDrawElements(GL_TRIANGLES, mesh->index_count, GL_UNSIGNED_INT, 0);
}


void mesh_destroy(Mesh *mesh) {
	glDeleteVertexArrays(1, &mesh->vao);
	glDeleteBuffers(1, &mesh->vbo);
	glDeleteBuffers(1, &mesh->ebo);
	*mesh = (Mesh){0};
}