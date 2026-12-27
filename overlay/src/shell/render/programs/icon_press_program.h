#pragma once

#include "render/backend/render_extension.h"
#include "render/core/shader_program.h"
#include "render/core/texture_handle.h"

#include <GLES2/gl2.h>

struct CustomDrawContext;
struct IconPressStyle;

class IconPressProgram final : public RenderExtension {
public:
  void ensureInitialized();
  void destroy() override;
  void abandon() noexcept override;
  // `mask` supplies the outline by its alpha, fitted inside width x height like the icon itself.
  void draw(
      const CustomDrawContext& context, float width, float height, TextureId mask, float maskAspect,
      const IconPressStyle& style
  ) const;

private:
  ShaderProgram m_program;
  GLint m_positionLoc = -1;
  GLint m_surfaceSizeLoc = -1;
  GLint m_sizeLoc = -1;
  GLint m_transformLoc = -1;
  GLint m_maskLoc = -1;
  GLint m_maskScaleLoc = -1;
  GLint m_hasMaskLoc = -1;
  GLint m_originLoc = -1;
  GLint m_dimLoc = -1;
  GLint m_lightLoc = -1;
  GLint m_radiusLoc = -1;
  GLint m_opacityLoc = -1;
};
