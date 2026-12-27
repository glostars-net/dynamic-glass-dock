#include "shell/render/programs/icon_press_program.h"

#include "render/scene/custom_draw_node.h"
#include "shell/render/icon_press_node.h"

#include <array>
#include <cmath>
#include <stdexcept>

namespace {

  constexpr float kGatheredRadius = 0.45F; // reach of the light, in icon sizes
  constexpr float kSpreadRadius = 1.35F;

  constexpr char kVertexShader[] = R"(
precision highp float;
attribute vec2 a_position;
uniform vec2 u_surfaceSize;
uniform vec2 u_size;
uniform mat3 u_transform;
varying vec2 v_uv;

void main() {
    v_uv = a_position;
    vec2 pixel = (u_transform * vec3(a_position * u_size, 1.0)).xy / u_surfaceSize;
    gl_Position = vec4(pixel.x * 2.0 - 1.0, 1.0 - pixel.y * 2.0, 0.0, 1.0);
}
)";

  constexpr char kFragmentShader[] = R"(
precision highp float;
uniform sampler2D u_mask;
uniform vec2 u_maskScale;
uniform float u_hasMask;
uniform vec2 u_origin;
uniform float u_dim;
uniform float u_light;
uniform float u_radius;
uniform float u_opacity;
varying vec2 v_uv;

void main() {
    float coverage;
    if (u_hasMask > 0.5) {
        vec2 uv = (v_uv - 0.5) * u_maskScale + 0.5;
        vec2 inside = step(vec2(0.0), uv) * step(uv, vec2(1.0));
        coverage = texture2D(u_mask, clamp(uv, 0.0, 1.0)).a * inside.x * inside.y;
    } else {
        coverage = 1.0 - smoothstep(0.25, 0.5, distance(v_uv, vec2(0.5)));
    }
    coverage *= u_opacity;

    float light = u_light * (1.0 - smoothstep(0.0, u_radius, distance(v_uv, u_origin)));
    // White light over a black veil, premultiplied.
    gl_FragColor = vec4(vec3(light), light + u_dim * (1.0 - light)) * coverage;
}
)";

} // namespace

void IconPressProgram::ensureInitialized() {
  if (m_program.isValid()) {
    return;
  }

  m_program.create(kVertexShader, kFragmentShader);

  const GLuint id = m_program.id();
  m_positionLoc = glGetAttribLocation(id, "a_position");
  m_surfaceSizeLoc = glGetUniformLocation(id, "u_surfaceSize");
  m_sizeLoc = glGetUniformLocation(id, "u_size");
  m_transformLoc = glGetUniformLocation(id, "u_transform");
  m_maskLoc = glGetUniformLocation(id, "u_mask");
  m_maskScaleLoc = glGetUniformLocation(id, "u_maskScale");
  m_hasMaskLoc = glGetUniformLocation(id, "u_hasMask");
  m_originLoc = glGetUniformLocation(id, "u_origin");
  m_dimLoc = glGetUniformLocation(id, "u_dim");
  m_lightLoc = glGetUniformLocation(id, "u_light");
  m_radiusLoc = glGetUniformLocation(id, "u_radius");
  m_opacityLoc = glGetUniformLocation(id, "u_opacity");

  if (m_positionLoc < 0
      || m_surfaceSizeLoc < 0
      || m_sizeLoc < 0
      || m_transformLoc < 0
      || m_maskLoc < 0
      || m_maskScaleLoc < 0
      || m_hasMaskLoc < 0
      || m_originLoc < 0
      || m_dimLoc < 0
      || m_lightLoc < 0
      || m_radiusLoc < 0
      || m_opacityLoc < 0) {
    throw std::runtime_error("failed to query icon press shader locations");
  }
}

void IconPressProgram::destroy() { m_program.destroy(); }

void IconPressProgram::abandon() noexcept { m_program.abandon(); }

void IconPressProgram::draw(
    const CustomDrawContext& context, float width, float height, TextureId mask, float maskAspect,
    const IconPressStyle& style
) const {
  if (!m_program.isValid() || width <= 0.0F || height <= 0.0F || maskAspect <= 0.0F) {
    return;
  }

  constexpr std::array<GLfloat, 12> kQuad = {
      0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 1.0F, 0.0F, 1.0F, 1.0F,
  };
  const float aspect = maskAspect * height / width; // above 1 the icon is wider than its box

  glUseProgram(m_program.id());
  glUniform2f(m_surfaceSizeLoc, context.surfaceWidth, context.surfaceHeight);
  glUniform2f(m_sizeLoc, width, height);
  glUniformMatrix3fv(m_transformLoc, 1, GL_FALSE, context.transform.m.data());
  glUniform2f(m_maskScaleLoc, aspect < 1.0F ? 1.0F / aspect : 1.0F, aspect > 1.0F ? aspect : 1.0F);
  glUniform1f(m_hasMaskLoc, mask.valid() ? 1.0F : 0.0F);
  glUniform2f(m_originLoc, style.originX, style.originY);
  glUniform1f(m_dimLoc, style.dim);
  glUniform1f(m_lightLoc, style.light);
  glUniform1f(m_radiusLoc, std::lerp(kGatheredRadius, kSpreadRadius, style.spread));
  glUniform1f(m_opacityLoc, context.opacity);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(mask.value()));
  glUniform1i(m_maskLoc, 0);

  const auto position = static_cast<GLuint>(m_positionLoc);
  glVertexAttribPointer(position, 2, GL_FLOAT, GL_FALSE, 0, kQuad.data());
  glEnableVertexAttribArray(position);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glDisableVertexAttribArray(position);
}
