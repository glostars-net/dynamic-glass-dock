#include "shell/render/icon_press_node.h"

#include "render/backend/render_backend.h"
#include "shell/render/programs/icon_press_program.h"
#include "ui/controls/image.h"

void IconPressNode::setStyle(const IconPressStyle& style) {
  setVisible(style.dim > 0.0F || style.light > 0.0F);
  if (m_style == style) {
    return;
  }
  m_style = style;
  markPaintDirty();
}

void IconPressNode::draw(RenderBackend& backend, const CustomDrawContext& context) const {
  const Node* icon = parent();
  if (icon == nullptr) {
    return;
  }
  auto& program = backend.extension<IconPressProgram>();
  program.ensureInitialized();
  program.draw(
      context, icon->width(), icon->height(), m_icon != nullptr ? m_icon->textureId() : TextureId{},
      m_icon != nullptr ? m_icon->aspectRatio() : 1.0F, m_style
  );
}
