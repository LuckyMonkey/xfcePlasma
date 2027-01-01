/* frost-frame: one still picture out of a moving background. Draws a shader of runtime/tie-dye-wallpaper/shaders at one
 * moment and writes it as PPM. Needs no screen and no graphics chip (EGL without a surface; Mesa's software drawing will
 * do), so it runs on a server and the laptop only ever shows pictures.
 *   frost-frame SHADER.fs SECONDS WIDTH HEIGHT > frame.ppm */
#include <epoxy/egl.h>
#include <epoxy/gl.h>
#include <stdio.h>
#include <stdlib.h>

static char *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    char *s = calloc(1, 1 << 20);
    if (!f || !s || !fread(s, 1, (1 << 20) - 1, f)) { fprintf(stderr, "cannot read %s\n", path); exit(1); }
    fclose(f);
    return s;
}

static GLuint compile(GLenum kind, const char *src)
{
    GLuint s = glCreateShader(kind);
    GLint ok;
    char log[2000];
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(s, sizeof log, NULL, log); fprintf(stderr, "%s\n", log); exit(1); }
    return s;
}

int main(int argc, char **argv)
{
    static const char vs[] = "#version 330\nout vec2 fragTexCoord; out vec4 fragColor;\n"
        "void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); fragTexCoord = vec2(p.x, 1.0 - p.y); fragColor = vec4(1);"
        " gl_Position = vec4(p * 2.0 - 1.0, 0, 1); }";
    static const EGLint want[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3, EGL_NONE };
    if (argc != 5) { fprintf(stderr, "frost-frame SHADER.fs SECONDS WIDTH HEIGHT > frame.ppm\n"); return 2; }
    int w = atoi(argv[3]), h = atoi(argv[4]);
    EGLDisplay d = eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
    if (w < 1 || h < 1 || w > 8192 || h > 8192 || !eglInitialize(d, NULL, NULL) || !eglBindAPI(EGL_OPENGL_API)) { fprintf(stderr, "no EGL, or a bad size\n"); return 1; }
    EGLContext c = eglCreateContext(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, want);
    if (!c || !eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, c)) { fprintf(stderr, "no OpenGL 3.3\n"); return 1; }
    GLuint p = glCreateProgram(), fb, tex, va;
    GLint ok;
    glAttachShader(p, compile(GL_VERTEX_SHADER, vs));
    glAttachShader(p, compile(GL_FRAGMENT_SHADER, slurp(argv[1])));
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { fprintf(stderr, "does not link\n"); return 1; }
    glGenVertexArrays(1, &va); glBindVertexArray(va);
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
    glGenFramebuffers(1, &fb); glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    glViewport(0, 0, w, h);
    glUseProgram(p);
    glUniform2f(glGetUniformLocation(p, "resolution"), (float)w, (float)h);
    glUniform1f(glGetUniformLocation(p, "time"), (float)atof(argv[2]));
    glUniform1f(glGetUniformLocation(p, "speed"), 1);
    glUniform1f(glGetUniformLocation(p, "fade"), 1);
    glUniform1f(glGetUniformLocation(p, "fadeTarget"), 1);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    unsigned char *px = malloc((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px);
    if (glGetError()) { fprintf(stderr, "drawing failed\n"); return 1; }
    printf("P6 %d %d 255\n", w, h);
    for (int y = h - 1; y >= 0; y--) fwrite(px + (size_t)y * w * 3, 3, w, stdout);
    return fflush(stdout) != 0;
}
