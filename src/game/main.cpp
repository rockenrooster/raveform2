#include <SDL3/SDL_main.h>

#include "game/app.h"

int main(int argc, char** argv) {
    static rv::App app;
    return app.run(argc, argv);
}
