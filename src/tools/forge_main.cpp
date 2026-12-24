// The forge: sculpts the models and draws the typefaces.   raveform2_forge <assets folder> [models|font|all] [names [keep]]
// `names` (shipcore,shipblader,...): only these finely, the others roughly, for drafts; with `keep` the others stay as they are in models.bin.
#include <cstdio>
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
        rv::ModelPack p, old;
        std::vector<rv::u8> was;
        if (argc > 4)
            if (FILE* f = std::fopen((dir + "/models.bin").c_str(), "rb")) {
                std::fseek(f, 0, SEEK_END), was.resize(size_t(std::ftell(f))), std::fseek(f, 0, SEEK_SET);
                if (std::fread(was.data(), 1, was.size(), f) != was.size()) was.clear();
                std::fclose(f);
            }
        const bool keep = !was.empty() && rv::readModels(was.data(), was.size(), old);
        rv::sculptAll(p, argc > 3 ? argv[3] : nullptr, keep ? &old : nullptr);
        ok = rv::writeModels((dir + "/models.bin").c_str(), p) && ok;
    }
    return ok ? 0 : 1;
}
