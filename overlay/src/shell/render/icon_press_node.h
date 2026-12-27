#pragma once

#include "render/scene/custom_draw_node.h"

class Image;

struct IconPressStyle {
  float dim = 0.0F;     // black laid over the icon, 0 to 1
  float light = 0.0F;   // white light on top of that, 0 to 1
  float spread = 0.0F;  // 0 gathered at the origin, 1 across the icon
  float originX = 0.5F; // as a share of the icon's size
  float originY = 0.5F;

  bool operator==(const IconPressStyle&) const = default;
};

// Darkens and lights up the icon it is a child of, inside the icon's own outline.
class IconPressNode final : public CustomDrawNode {
public:
  // `icon` gives the outline and must outlive this node. Without one, or before it has loaded, a soft disc is used.
  explicit IconPressNode(const Image* icon) : m_icon(icon) {
    setHitTestVisible(false);
    setParticipatesInLayout(false);
    setVisible(false);
  }

  void setStyle(const IconPressStyle& style);
  void draw(RenderBackend& backend, const CustomDrawContext& context) const override;

private:
  const Image* m_icon = nullptr;
  IconPressStyle m_style;
};
