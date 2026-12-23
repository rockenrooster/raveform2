// The forge: sculpts the models and draws the typefaces.   raveform2_forge <assets folder> [models|font|all] [names]
#include <cstring>
#include <string>

#include "forge/font.h"
#include "forge/models.h"

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::string dir = argv[1];
    const char* what = argc > 2 ? argv[2] : "all";
    bool ok = true;
    if (!std::strcmp(what, "all") || !std::strcmp(what, "font")) {
        rv::FontPack f;
        rv::drawFont(f);
        ok = rv::writeFont((dir + "/font.bin").c_str(), f) && ok;
    }
    if (!std::strcmp(what, "all") || !std::strcmp(what, "models")) {
        rv::ModelPack p;
        rv::sculptAll(p, argc > 3 ? argv[3] : nullptr);
        ok = rv::writeModels((dir + "/models.bin").c_str(), p) && ok;
    }
    return ok ? 0 : 1;
}
