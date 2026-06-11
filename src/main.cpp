#include <GLES3/gl3.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <math.h>
#include <stdio.h>

static GLuint g_program  = 0;
static GLuint g_vao      = 0;
static GLint  g_u_angle  = -1;  // uniform location

// ---------------------------------------------------------------------------
// Shaders
// ---------------------------------------------------------------------------
static const char* kVertSrc = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec3 aColor;
out vec3 vColor;

uniform float uAngle;

void main() {
    float c = cos(uAngle);
    float s = sin(uAngle);
    vec2 rotated = vec2(c * aPos.x - s * aPos.y,
                        s * aPos.x + c * aPos.y);
    vColor      = aColor;
    gl_Position = vec4(rotated, 0.0, 1.0);
}
)";

static const char* kFragSrc = R"(#version 300 es
precision mediump float;
in  vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(vColor, 1.0);
}
)";

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static GLuint compile_shader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        printf("Shader error: %s\n", log);
    }
    return s;
}

static GLuint link_program(const char* vert, const char* frag) {
    GLuint p  = glCreateProgram();
    GLuint vs = compile_shader(GL_VERTEX_SHADER,   vert);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, frag);
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return p;
}

// ---------------------------------------------------------------------------
// Init
// ---------------------------------------------------------------------------
static void init() {
    // clang-format off
    //         X      Y      R     G     B
    float verts[] = {
         0.0f,  0.6f,  1.0f, 0.2f, 0.2f,   // top   – red
        -0.5f, -0.4f,  0.2f, 1.0f, 0.2f,   // left  – green
         0.5f, -0.4f,  0.2f, 0.2f, 1.0f,   // right – blue
    };
    // clang-format on

    GLuint vbo;
    glGenVertexArrays(1, &g_vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(g_vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(2 * sizeof(float)));

    glBindVertexArray(0);

    g_program = link_program(kVertSrc, kFragSrc);
    g_u_angle = glGetUniformLocation(g_program, "uAngle");
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------
static void main_loop() {
    // emscripten_get_now() returns milliseconds since page load
    float angle = (float)(emscripten_get_now() / 1000.0) * 1.2f; // 1.2 rad/s

    glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glUseProgram(g_program);
    glUniform1f(g_u_angle, angle);
    glBindVertexArray(g_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------
int main() {
    EmscriptenWebGLContextAttributes attr;
    emscripten_webgl_init_context_attributes(&attr);
    attr.majorVersion = 2;
    attr.minorVersion = 0;

    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE ctx =
        emscripten_webgl_create_context("#canvas", &attr);
    if (ctx <= 0) {
        printf("Failed to create WebGL2 context\n");
        return 1;
    }
    emscripten_webgl_make_context_current(ctx);

    init();
    emscripten_set_main_loop(main_loop, 0, 1);
    return 0;
}
