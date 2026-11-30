// 2026-11-13
#include "render/world-shader.h"

#include "render/render-command.h"

namespace mimita::game::render {

namespace {

// Uniforms default to zero in GL; the ambient tint must default to neutral so
// passes that do not submit world lighting (cosmetics, previews) keep the
// shipped appearance.
void applyNeutralUniforms(WorldShader& shader) {
    shader.use();
    uniform3f(shader.uniform("uAmbientColor"), 1.0f, 1.0f, 1.0f);
}

} // namespace

bool WorldShader::ensureLoaded() {
    if (mProgram.valid())
        return true;
    if (!mProgram.load("shaders/basic.vert", "shaders/basic.frag"))
        return false;
    applyNeutralUniforms(*this);
    return true;
}

bool WorldShader::reloadIfChanged() {
    if (!mProgram.valid())
        return ensureLoaded();
    if (!mProgram.reloadIfChanged())
        return false;
    applyNeutralUniforms(*this);
    return true;
}

WorldShader& worldShader() {
    static WorldShader instance;
    return instance;
}

}  // namespace mimita::game::render
