// Standalone SDL video probe. Run from a logged-in macOS desktop session.
#define SDL_MAIN_HANDLED
#define GL_SILENCE_DEPRECATION
#include <SDL.h>
#include <SDL_opengl.h>
#include <cstdio>

static bool probe(bool es) {
    const char* label = es ? "GLES 2.0" : "Desktop GL 2.1";
    SDL_GL_ResetAttributes();
    if (SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, es ? SDL_GL_CONTEXT_PROFILE_ES : 0) ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2) ||
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, es ? 0 : 1) ||
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1)) {
        std::printf("%s attributes failed: %s\n", label, SDL_GetError());
        return false;
    }
    auto* window = SDL_CreateWindow("SDL video probe", 0, 0, 64, 64,
                                    SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
    if (!window) {
        std::printf("%s window failed: %s\n", label, SDL_GetError());
        return false;
    }
    auto context = SDL_GL_CreateContext(window);
    bool ok = context != nullptr;
    if (!context) {
        std::printf("%s context failed: %s\n", label, SDL_GetError());
    } else {
        auto version = reinterpret_cast<decltype(&glGetString)>(SDL_GL_GetProcAddress("glGetString"));
        const auto* name = version ? version(GL_VERSION) : nullptr;
        std::printf("%s version: %s\n", label, name ? reinterpret_cast<const char*>(name) : "unknown");
        ok = name != nullptr;
        if (!es) {
            GLubyte pixel[4]{};
            glClearColor(0, 1, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            const auto error = glGetError();
            std::printf("RGB %u %u %u, GL error %u\n", pixel[0], pixel[1], pixel[2], error);
            ok = ok && error == GL_NO_ERROR && !pixel[0] && pixel[1] == 255 && !pixel[2];
        }
        SDL_GL_DeleteContext(context);
    }
    SDL_DestroyWindow(window);
    return ok;
}

int main() {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL video initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    std::printf("Driver: %s\n", SDL_GetCurrentVideoDriver());
    const bool desktop = probe(false);
    probe(true); // Informational only. The proposed macOS backend uses desktop GL.
    SDL_Quit();
    return desktop ? 0 : 1;
}
