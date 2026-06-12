#include <GLES3/gl3.h>
#include <emscripten.h>
#include <emscripten/html5.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

static GLuint g_program = 0;
static GLuint g_vao     = 0;
static GLint  g_u_mvp   = -1;

// ---------------------------------------------------------------------------
// Shaders
// ---------------------------------------------------------------------------
static const char* kVertSrc = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
out vec3 vColor;

uniform mat4 uMVP;

void main() {
    vColor      = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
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
// Minimal math: column-major mat4
// ---------------------------------------------------------------------------
typedef float Mat4[16];

static void mat4_identity(Mat4 m) {
    memset(m, 0, sizeof(Mat4));
    m[0] = m[5] = m[10] = m[15] = 1.0f;
}

static void mat4_multiply(Mat4 out, const Mat4 a, const Mat4 b) {
    Mat4 tmp;
    for (int col = 0; col < 4; ++col)
        for (int row = 0; row < 4; ++row) {
            tmp[col * 4 + row] = 0.0f;
            for (int k = 0; k < 4; ++k)
                tmp[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k];
        }
    memcpy(out, tmp, sizeof(Mat4));
}

// Rotation around the Y axis
static void mat4_rotate_y(Mat4 m, float angle) {
    mat4_identity(m);
    float c = cosf(angle), s = sinf(angle);
    m[0]  =  c;
    m[2]  = -s;
    m[8]  =  s;
    m[10] =  c;
}

// Rotation around the X axis
static void mat4_rotate_x(Mat4 m, float angle) {
    mat4_identity(m);
    float c = cosf(angle), s = sinf(angle);
    m[5]  =  c;
    m[6]  =  s;
    m[9]  = -s;
    m[10] =  c;
}

// Perspective projection (fov in radians)
static void mat4_perspective(Mat4 m, float fov, float aspect, float near, float far) {
    memset(m, 0, sizeof(Mat4));
    float f = 1.0f / tanf(fov * 0.5f);
    m[0]  = f / aspect;
    m[5]  = f;
    m[10] = (far + near) / (near - far);
    m[11] = -1.0f;
    m[14] = (2.0f * far * near) / (near - far);
}

// Translation
static void mat4_translate(Mat4 m, float x, float y, float z) {
    mat4_identity(m);
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

// ---------------------------------------------------------------------------
// Pyramid geometry
// ---------------------------------------------------------------------------
//  Apex at (0, 0.7, 0), base corners at (±0.6, -0.5, ±0.6)
//  Layout per vertex: X Y Z R G B
// ---------------------------------------------------------------------------
// clang-format off
static const float kVerts[] = {
    // Front face
     0.0f,  0.7f,  0.0f,   1.0f, 0.3f, 0.3f,  // apex
    -0.6f, -0.5f,  0.6f,   1.0f, 0.3f, 0.3f,
     0.6f, -0.5f,  0.6f,   1.0f, 0.3f, 0.3f,

    // Right face
     0.0f,  0.7f,  0.0f,   0.3f, 1.0f, 0.3f,  // apex
     0.6f, -0.5f,  0.6f,   0.3f, 1.0f, 0.3f,
     0.6f, -0.5f, -0.6f,   0.3f, 1.0f, 0.3f,

    // Back face
     0.0f,  0.7f,  0.0f,   0.3f, 0.3f, 1.0f,  // apex
     0.6f, -0.5f, -0.6f,   0.3f, 0.3f, 1.0f,
    -0.6f, -0.5f, -0.6f,   0.3f, 0.3f, 1.0f,

    // Left face
     0.0f,  0.7f,  0.0f,   1.0f, 1.0f, 0.3f,  // apex
    -0.6f, -0.5f, -0.6f,   1.0f, 1.0f, 0.3f,
    -0.6f, -0.5f,  0.6f,   1.0f, 1.0f, 0.3f,

    // Base (two triangles)
    -0.6f, -0.5f,  0.6f,   0.5f, 0.5f, 0.5f,
     0.6f, -0.5f,  0.6f,   0.5f, 0.5f, 0.5f,
     0.6f, -0.5f, -0.6f,   0.5f, 0.5f, 0.5f,

    -0.6f, -0.5f,  0.6f,   0.5f, 0.5f, 0.5f,
     0.6f, -0.5f, -0.6f,   0.5f, 0.5f, 0.5f,
    -0.6f, -0.5f, -0.6f,   0.5f, 0.5f, 0.5f,
};
// clang-format on

static const int kVertCount = sizeof(kVerts) / (6 * sizeof(float));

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
    GLuint vbo;
    glGenVertexArrays(1, &g_vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(g_vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kVerts), kVerts, GL_STATIC_DRAW);

    // aPos   – 3 floats, stride = 6 floats
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    // aColor – 3 floats
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));

    glBindVertexArray(0);

    g_program = link_program(kVertSrc, kFragSrc);
    g_u_mvp   = glGetUniformLocation(g_program, "uMVP");

    glEnable(GL_DEPTH_TEST);
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------
static void main_loop() {
    float t     = (float)(emscripten_get_now() / 1000.0);
    float angle = t * 1.0f; // 1 rad/s

    // Model: tilt 30° down on X so multiple faces are visible, then spin on Y
    Mat4 rot_x, rot_y, model;
    mat4_rotate_x(rot_x, 0.5f);  // ~30 degrees down
    mat4_rotate_y(rot_y, angle);
    mat4_multiply(model, rot_y, rot_x);

    // View: pull camera back and up
    Mat4 view;
    mat4_translate(view, 0.0f, -0.2f, -2.5f);

    // Projection: 60-degree fov, 4:3 aspect
    Mat4 proj;
    mat4_perspective(proj, 60.0f * (3.14159f / 180.0f), 640.0f / 480.0f, 0.1f, 100.0f);

    // MVP = proj * view * model
    Mat4 mv, mvp;
    mat4_multiply(mv,  view,  model);
    mat4_multiply(mvp, proj,  mv);

    glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(g_program);
    glUniformMatrix4fv(g_u_mvp, 1, GL_FALSE, mvp);
    glBindVertexArray(g_vao);
    glDrawArrays(GL_TRIANGLES, 0, kVertCount);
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
