#include "Grid.h"
#include <vector>

void Grid::Init(int size, float step) {
    std::vector<float> vertices;

    // Trazamos la rejilla sobre el plano XZ.
    for (int i = -size; i <= size; ++i) {
        float pos = i * step;

        // Variamos X para dibujar las líneas paralelas al eje Z.
        // Guardamos primero la posición de cada vértice y después su color.
        vertices.push_back(pos);
        vertices.push_back(0.0f);
        vertices.push_back((float)-size * step);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);  // Usamos el mismo gris en toda la rejilla.

        vertices.push_back(pos);
        vertices.push_back(0.0f);
        vertices.push_back((float)size * step);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);

        // Variamos Z para dibujar las líneas paralelas al eje X.
        vertices.push_back((float)-size * step);
        vertices.push_back(0.0f);
        vertices.push_back(pos);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);

        vertices.push_back((float)size * step);
        vertices.push_back(0.0f);
        vertices.push_back(pos);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);
        vertices.push_back(0.5f);
    }

    // Contamos seis valores por vértice, tres de posición y tres de color.
    vertexCount = static_cast<int>(vertices.size() / 6);

    // Subimos los vértices a la GPU y configuramos sus atributos.
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(
        GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    // Leemos la posición en el atributo 0.
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Leemos el color en el atributo 3, justo después de la posición.
    glVertexAttribPointer(
        3, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(3);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void Grid::Draw() {
    glBindVertexArray(VAO);
    glDrawArrays(GL_LINES, 0, vertexCount);
    glBindVertexArray(0);
}

Grid::~Grid() {
    CleanUp();
}

void Grid::CleanUp() {
    if (VAO) glDeleteVertexArrays(1, &VAO);
    if (VBO) glDeleteBuffers(1, &VBO);
    VAO = VBO = 0;
    vertexCount = 0;
}
