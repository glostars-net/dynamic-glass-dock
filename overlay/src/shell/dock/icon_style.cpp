#include "shell/dock/icon_style.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace shell::dock {

  namespace {

    struct Rgb {
      float r = 0.0F;
      float g = 0.0F;
      float b = 0.0F;

      Rgb operator+(const Rgb& o) const { return {r + o.r, g + o.g, b + o.b}; }
      Rgb operator-(const Rgb& o) const { return {r - o.r, g - o.g, b - o.b}; }
      Rgb operator*(float k) const { return {r * k, g * k, b * k}; }
    };

    struct Rgba {
      Rgb color;
      float a = 0.0F;
    };

    constexpr Rgb kWhite{1.0F, 1.0F, 1.0F};
    constexpr Rgb kBlack{0.0F, 0.0F, 0.0F};
    // Tile edge length relative to the icon cell, leaving room for a clean antialiased edge.
    constexpr float kTileExtent = 0.965F;
    // How much of the tile a free-form icon (a circle, a fox, a cone) covers.
    constexpr float kFreeformExtent = 0.74F;
    constexpr float kOpaqueEnough = 0.5F;

    float square(float v) { return v * v; }
    float saturate(float v) { return std::clamp(v, 0.0F, 1.0F); }
    float smoothstep(float lo, float hi, float v) {
      const float t = saturate((v - lo) / (hi - lo));
      return t * t * (3.0F - 2.0F * t);
    }
    Rgb mix(const Rgb& a, const Rgb& b, float t) { return a + (b - a) * t; }
    Rgb clampRgb(const Rgb& c) { return {saturate(c.r), saturate(c.g), saturate(c.b)}; }
    Rgb gray(float v) { return {v, v, v}; }
    float luma(const Rgb& c) { return 0.299F * c.r + 0.587F * c.g + 0.114F * c.b; }
    float chroma(const Rgb& c) { return std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b}); }
    float distance(const Rgb& a, const Rgb& b) {
      const Rgb d = a - b;
      return std::sqrt((d.r * d.r + d.g * d.g + d.b * d.b) / 3.0F);
    }

    // Moves a color to the given brightness while keeping its hue.
    Rgb withLuma(const Rgb& c, float target) {
      const float current = luma(c);
      if (current >= target) {
        return c * (target / std::max(current, 1e-4F));
      }
      return mix(c, kWhite, (target - current) / std::max(1.0F - current, 1e-4F));
    }

    std::size_t at(int x, int y, int width) {
      return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
    }

    // Tile coordinates run from -1 to 1 across the tile. Returns the distance to the tile edge in the same units,
    // positive inside, and the outward normal.
    // The shape is a superellipse of the fifth degree, close to the continuous corners of macOS and iOS icons.
    struct Edge {
      float inside = 0.0F;
      float nx = 0.0F;
      float ny = 0.0F;
    };
    Edge tileEdge(float u, float v) {
      const float au = std::abs(u);
      const float av = std::abs(v);
      const float au4 = au * au * au * au;
      const float av4 = av * av * av * av;
      const float sum = au4 * au + av4 * av;
      if (sum < 1e-6F) {
        return {.inside = 1.0F};
      }
      const float f = std::pow(sum, 0.2F);
      const float scale = f / sum;
      const float gu = std::copysign(au4 * scale, u);
      const float gv = std::copysign(av4 * scale, v);
      const float length = std::max(std::sqrt(gu * gu + gv * gv), 1e-4F);
      return {.inside = (1.0F - f) / length, .nx = gu / length, .ny = gv / length};
    }

    // Weights that average a source axis over a box around each output pixel, with bilinear taps. The box is the same
    // in both directions, so rows and columns can be resampled one after the other.
    struct Resampler {
      int span = 0; // weights per output pixel
      std::vector<int> first;
      std::vector<float> weights;

      Resampler(const std::vector<float>& coordinates, float center, float reach, float footprint, int length) {
        const int taps = std::clamp(static_cast<int>(std::ceil(footprint)), 1, 8) + 1;
        span = static_cast<int>(std::ceil(footprint)) + 3;
        first.reserve(coordinates.size());
        weights.assign(coordinates.size() * static_cast<std::size_t>(span), 0.0F);
        for (std::size_t i = 0; i < coordinates.size(); ++i) {
          const float middle = center + coordinates[i] * reach;
          const int start = static_cast<int>(std::floor(middle - footprint * 0.5F - 0.5F));
          first.push_back(start);
          for (int tap = 0; tap < taps; ++tap) {
            const float p = middle + ((static_cast<float>(tap) + 0.5F) / static_cast<float>(taps) - 0.5F) * footprint;
            if (p < 0.0F || p > static_cast<float>(length)) {
              continue; // outside the image is transparent
            }
            const float below = std::floor(p - 0.5F);
            const float fraction = p - 0.5F - below;
            const int slot = std::clamp(static_cast<int>(below) - start, 0, span - 2);
            float* w = weights.data() + i * static_cast<std::size_t>(span) + slot;
            w[0] += (1.0F - fraction) / static_cast<float>(taps);
            w[1] += fraction / static_cast<float>(taps);
          }
        }
      }

      [[nodiscard]] const float* at(int output) const {
        return weights.data() + static_cast<std::ptrdiff_t>(output) * span;
      }
    };

    struct Premultiplied {
      float r = 0.0F;
      float g = 0.0F;
      float b = 0.0F;
      float a = 0.0F;

      void add(const Premultiplied& o, float k) {
        r += o.r * k;
        g += o.g * k;
        b += o.b * k;
        a += o.a * k;
      }
    };

    // Resamples the image to one straight-alpha pixel per output pixel, averaging colors by their alpha.
    template <typename Store>
    void resample(const LoadedImageFile& image, const Resampler& columns, const Resampler& rows, Store&& store) {
      const int width = static_cast<int>(columns.first.size());
      const int height = static_cast<int>(rows.first.size());
      // Each source row in use is scaled once and kept for as long as the output rows need it.
      const auto span = static_cast<std::size_t>(rows.span);
      std::vector<Premultiplied> scaled(span * static_cast<std::size_t>(width));
      std::vector<int> held(span, -1);
      const auto scaledRow = [&](int y) {
        const auto slot = static_cast<std::size_t>(y) % span;
        Premultiplied* const line = scaled.data() + slot * static_cast<std::size_t>(width);
        if (held[slot] == y) {
          return line;
        }
        held[slot] = y;
        const std::uint8_t* const pixels = image.rgba.data() + at(0, y, image.width) * 4U;
        for (int x = 0; x < width; ++x) {
          Premultiplied sum;
          const float* const weights = columns.at(x);
          for (int k = 0; k < columns.span; ++k) {
            const std::uint8_t* const p = pixels
                + static_cast<std::ptrdiff_t>(
                      std::clamp(columns.first[static_cast<std::size_t>(x)] + k, 0, image.width - 1)
                  ) * 4;
            const float a = weights[k] * static_cast<float>(p[3]);
            sum.r += static_cast<float>(p[0]) * a;
            sum.g += static_cast<float>(p[1]) * a;
            sum.b += static_cast<float>(p[2]) * a;
            sum.a += a;
          }
          line[x] = sum;
        }
        return line;
      };

      std::vector<Premultiplied> line(static_cast<std::size_t>(width));
      for (int y = 0; y < height; ++y) {
        std::ranges::fill(line, Premultiplied{});
        const float* const weights = rows.at(y);
        for (int k = 0; k < rows.span; ++k) {
          if (weights[k] == 0.0F) {
            continue;
          }
          const Premultiplied* const from =
              scaledRow(std::clamp(rows.first[static_cast<std::size_t>(y)] + k, 0, image.height - 1));
          for (int x = 0; x < width; ++x) {
            line[static_cast<std::size_t>(x)].add(from[x], weights[k]);
          }
        }
        for (int x = 0; x < width; ++x) {
          const Premultiplied& sum = line[static_cast<std::size_t>(x)];
          if (sum.a > 1e-3F) {
            const float scale = 1.0F / (sum.a * 255.0F);
            store(at(x, y, width), Rgba{.color = {sum.r * scale, sum.g * scale, sum.b * scale}, .a = sum.a / 255.0F});
          }
        }
      }
    }

    struct Bounds {
      float x = 0.0F;
      float y = 0.0F;
      float width = 0.0F;
      float height = 0.0F;
    };

    // Bounds of the solid part, so a baked-in drop shadow doesn't shrink the icon. Faint icons use what they have.
    Bounds solidBounds(const LoadedImageFile& image) {
      std::uint8_t peak = 0;
      for (std::size_t i = 3; i < image.rgba.size(); i += 4) {
        peak = std::max(peak, image.rgba[i]);
      }
      if (peak < 8) {
        return {};
      }
      const float threshold = static_cast<float>(peak) * kOpaqueEnough;
      int left = image.width;
      int top = image.height;
      int right = -1;
      int bottom = -1;
      for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
          if (static_cast<float>(image.rgba[at(x, y, image.width) * 4U + 3U]) >= threshold) {
            left = std::min(left, x);
            right = std::max(right, x);
            top = std::min(top, y);
            bottom = std::max(bottom, y);
          }
        }
      }
      return {
          .x = static_cast<float>(left),
          .y = static_cast<float>(top),
          .width = static_cast<float>(right - left + 1),
          .height = static_cast<float>(bottom - top + 1),
      };
    }

    // One color per point, linear across the tile: matches flat backgrounds and the usual icon gradients.
    struct Gradient {
      Rgb base;
      Rgb dx;
      Rgb dy;
      Rgb value(float u, float v) const { return clampRgb(base + dx * u + dy * v); }
    };

    struct Sample {
      float u = 0.0F;
      float v = 0.0F;
      Rgb color;
    };

    // Least squares over a ring that is symmetric about both axes, where the three terms are nearly independent.
    Gradient fitGradient(const std::vector<Sample>& samples) {
      Rgb mean;
      float mu = 0.0F;
      float mv = 0.0F;
      const float inverse = 1.0F / static_cast<float>(samples.size());
      for (const auto& s : samples) {
        mean = mean + s.color * inverse;
        mu += s.u * inverse;
        mv += s.v * inverse;
      }
      float suu = 1e-4F;
      float svv = 1e-4F;
      float suv = 0.0F;
      Rgb su;
      Rgb sv;
      for (const auto& s : samples) {
        const float u = s.u - mu;
        const float v = s.v - mv;
        const Rgb c = s.color - mean;
        suu += u * u;
        svv += v * v;
        suv += u * v;
        su = su + c * u;
        sv = sv + c * v;
      }
      const float det = suu * svv - suv * suv;
      Gradient g;
      if (det > 1e-6F) {
        g.dx = (su * svv - sv * suv) * (1.0F / det);
        g.dy = (sv * suu - su * suv) * (1.0F / det);
      }
      g.base = mean - g.dx * mu - g.dy * mv;
      return g;
    }

    float median(std::vector<float> values) {
      const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
      std::ranges::nth_element(values, middle);
      return *middle;
    }

    // The icon taken apart: a background gradient and a symbol with its own color and coverage per pixel.
    struct Layers {
      std::vector<Rgb> symbol;
      std::vector<float> coverage;
      Gradient background;
      bool hasBackground = false; // the icon brought its own tile
      bool picture = false;       // a tile whose artwork can't be separated from its background
      float low = 0.0F;           // brightness range of the symbol
      float high = 1.0F;
    };

    void measureTones(Layers& layers) {
      std::vector<float> tones;
      for (std::size_t i = 0; i < layers.symbol.size(); ++i) {
        if (layers.coverage[i] > 0.85F) {
          tones.push_back(luma(layers.symbol[i]));
        }
      }
      if (tones.empty()) {
        return;
      }
      std::ranges::sort(tones);
      const auto last = static_cast<float>(tones.size() - 1);
      layers.low = tones[static_cast<std::size_t>(last * 0.04F)];
      layers.high = tones[static_cast<std::size_t>(last * 0.96F)];
    }

    // Coordinates and edge distance of every output pixel, shared by all steps.
    struct Grid {
      int size = 0;
      float tileHalf = 0.0F;
      std::vector<float> coordinates;
      std::vector<Edge> edges;

      explicit Grid(int cell) : size(cell), tileHalf(static_cast<float>(cell) * 0.5F * kTileExtent) {
        for (int i = 0; i < size; ++i) {
          coordinates.push_back((static_cast<float>(i) + 0.5F - static_cast<float>(size) * 0.5F) / tileHalf);
        }
        edges.reserve(coordinates.size() * coordinates.size());
        for (const float v : coordinates) {
          for (const float u : coordinates) {
            edges.push_back(tileEdge(u, v));
          }
        }
      }

      template <typename Visit> void each(Visit&& visit) const {
        std::size_t i = 0;
        for (const float v : coordinates) {
          for (const float u : coordinates) {
            visit(i, u, v);
            ++i;
          }
        }
      }
    };

    enum class Shape : std::uint8_t { Free, Tile, Disc };

    Shape detectShape(const Layers& layers, const Grid& grid, float aspect) {
      if (aspect < 0.92F || aspect > 1.087F) {
        return Shape::Free;
      }
      float tileCovered = 0.0F;
      float tileTotal = 0.0F;
      float discCovered = 0.0F;
      float discTotal = 0.0F;
      float outsideDisc = 0.0F;
      float outsideDiscTotal = 0.0F;
      grid.each([&](std::size_t i, float u, float v) {
        const float radius = std::sqrt(u * u + v * v);
        const float a = layers.coverage[i];
        if (grid.edges[i].inside > 0.03F) {
          tileCovered += a;
          tileTotal += 1.0F;
        }
        if (radius < 0.95F) {
          discCovered += a;
          discTotal += 1.0F;
        } else if (radius > 1.05F && std::max(std::abs(u), std::abs(v)) < 0.95F) {
          outsideDisc += a;
          outsideDiscTotal += 1.0F;
        }
      });
      if (tileCovered > tileTotal * 0.92F) {
        return Shape::Tile;
      }
      return discCovered > discTotal * 0.97F && outsideDisc < outsideDiscTotal * 0.10F ? Shape::Disc : Shape::Free;
    }

    // Fits the background and splits the symbol off it. Returns false when there is no clear background.
    bool splitBackground(Layers& layers, const Grid& grid, Shape shape) {
      // Distance from the edge of the icon's own shape.
      const auto depth = [&](std::size_t i, float u, float v) {
        return shape == Shape::Disc ? 1.0F - std::sqrt(u * u + v * v) : grid.edges[i].inside;
      };
      // Round icons often carry an outline, so look further in.
      const float ringStart = shape == Shape::Disc ? 0.12F : 0.07F;

      // The background is whatever runs along the inside of the edge, just past any baked-in rim.
      std::vector<Sample> ring;
      std::vector<float> reds;
      std::vector<float> greens;
      std::vector<float> blues;
      grid.each([&](std::size_t i, float u, float v) {
        const float d = depth(i, u, v);
        if (d > ringStart && d < ringStart + 0.10F && layers.coverage[i] > 0.85F) {
          const Rgb c = layers.symbol[i];
          ring.push_back({.u = u, .v = v, .color = c});
          reds.push_back(c.r);
          greens.push_back(c.g);
          blues.push_back(c.b);
        }
      });
      if (ring.size() < 16) {
        return false;
      }
      const std::size_t ringSize = ring.size();
      const Rgb typical{median(std::move(reds)), median(std::move(greens)), median(std::move(blues))};
      std::vector<Sample> kept;
      std::ranges::copy_if(ring, std::back_inserter(kept), [&](const Sample& s) {
        return distance(s.color, typical) < 0.24F;
      });
      if (kept.size() < 16) {
        return false;
      }
      layers.background = fitGradient(kept);
      // Refit without artwork that touches the ring.
      std::erase_if(kept, [&](const Sample& s) {
        return distance(s.color, layers.background.value(s.u, s.v)) > 0.09F;
      });
      if (kept.size() < std::max<std::size_t>(16, ringSize / 2)) {
        return false;
      }
      layers.background = fitGradient(kept);

      // Shading that fades out of the background without a visible edge belongs to the background too.
      std::vector<std::uint8_t> smooth(layers.coverage.size(), 0);
      std::vector<std::size_t> pending;
      grid.each([&](std::size_t i, float u, float v) {
        const float d = depth(i, u, v);
        if (d > ringStart
            && d < ringStart + 0.10F
            && distance(layers.symbol[i], layers.background.value(u, v)) < 0.05F) {
          smooth[i] = 1;
          pending.push_back(i);
        }
      });
      const auto size = static_cast<std::size_t>(grid.size);
      const float step = 2.6F / static_cast<float>(grid.size);
      while (!pending.empty()) {
        const std::size_t i = pending.back();
        pending.pop_back();
        const std::size_t x = i % size;
        const std::size_t y = i / size;
        const auto spread = [&](std::size_t next) {
          if (smooth[next] == 0
              && layers.coverage[next] > 0.9F
              && distance(layers.symbol[i], layers.symbol[next]) < step) {
            smooth[next] = 1;
            pending.push_back(next);
          }
        };
        if (x > 0) {
          spread(i - 1);
        }
        if (x + 1 < size) {
          spread(i + 1);
        }
        if (y > 0) {
          spread(i - size);
        }
        if (y + 1 < size) {
          spread(i + size);
        }
      }

      std::vector<float> coverage(layers.coverage.size(), 0.0F);
      float symbolArea = 0.0F;
      float shapeArea = 0.0F;
      grid.each([&](std::size_t i, float u, float v) {
        const float d = depth(i, u, v);
        if (d <= 0.0F) {
          return;
        }
        // Baked-in highlights and outlines hug the edge; let them go instead of keeping them as artwork.
        const float fade = shape == Shape::Disc ? smoothstep(0.08F, 0.15F, d) : smoothstep(0.02F, 0.075F, d);
        const float strict = 0.26F * (1.0F - smoothstep(0.06F, 0.24F, d));
        const float difference = distance(layers.symbol[i], layers.background.value(u, v));
        coverage[i] = smoothstep(0.055F + strict, 0.20F + strict, difference) * fade * layers.coverage[i];
        // Averaging over the neighbors keeps textured artwork from breaking up into specks.
        int neighbors = 0;
        const auto x = static_cast<int>(i % size);
        const auto y = static_cast<int>(i / size);
        for (int dy = -1; dy <= 1; ++dy) {
          for (int dx = -1; dx <= 1; ++dx) {
            const int nx = std::clamp(x + dx, 0, grid.size - 1);
            const int ny = std::clamp(y + dy, 0, grid.size - 1);
            neighbors += smooth[at(nx, ny, grid.size)];
          }
        }
        const float smoothness = smoothstep(0.30F, 0.70F, static_cast<float>(neighbors) / 9.0F);
        coverage[i] *= std::lerp(1.0F, smoothstep(0.26F, 0.40F, difference), smoothness);
        shapeArea += 1.0F;
        symbolArea += coverage[i];
      });
      if (symbolArea > shapeArea * 0.78F) {
        return false;
      }
      grid.each([&](std::size_t i, float u, float v) {
        const float a = coverage[i];
        if (a > 0.02F && a < 0.98F) {
          // Take the background back out of antialiased edges, or recoloring would leave a fringe.
          const Rgb behind = layers.background.value(u, v);
          const Rgb pure = clampRgb(behind + (layers.symbol[i] - behind) * (1.0F / std::max(a, 0.25F)));
          layers.symbol[i] = mix(pure, layers.symbol[i], a);
        }
      });
      layers.coverage = std::move(coverage);
      layers.hasBackground = true;
      return true;
    }

    Layers separate(const LoadedImageFile& image, const Bounds& bounds, const Grid& grid) {
      const auto sampled = [&](float extent) {
        Layers layers{
            .symbol = std::vector<Rgb>(grid.edges.size()),
            .coverage = std::vector<float>(grid.edges.size(), 0.0F),
            .background = {},
        };
        const float reach = std::max(bounds.width, bounds.height) * 0.5F / extent;
        const float cx = bounds.x + bounds.width * 0.5F;
        const float cy = bounds.y + bounds.height * 0.5F;
        const float footprint = reach / grid.tileHalf;
        const Resampler columns(grid.coordinates, cx, reach, footprint, image.width);
        const Resampler rows(grid.coordinates, cy, reach, footprint, image.height);
        resample(image, columns, rows, [&layers](std::size_t i, const Rgba& pixel) {
          layers.symbol[i] = pixel.color;
          layers.coverage[i] = pixel.a;
        });
        return layers;
      };

      Layers layers = sampled(1.0F);
      // Some themes draw see-through tiles. Judge those by their shape, not by how solid they are.
      std::vector<float> body;
      grid.each([&](std::size_t i, float, float) {
        if (grid.edges[i].inside > 0.07F && grid.edges[i].inside < 0.17F) {
          body.push_back(layers.coverage[i]);
        }
      });
      if (const float solid = body.empty() ? 1.0F : median(std::move(body)); solid > 0.25F && solid < 0.95F) {
        for (std::size_t i = 0; i < layers.coverage.size(); ++i) {
          layers.symbol[i] = mix(gray(0.12F), layers.symbol[i], layers.coverage[i]);
          layers.coverage[i] = std::min(1.0F, layers.coverage[i] / solid);
        }
      }
      const Shape shape = detectShape(layers, grid, bounds.width / bounds.height);
      if (shape != Shape::Free && splitBackground(layers, grid, shape)) {
        measureTones(layers);
        return layers;
      }
      if (shape == Shape::Tile) {
        // Artwork that fills the whole tile stays as it is, unless its square corners would be cut off.
        float corners = 0.0F;
        float cornerTotal = 0.0F;
        Rgb average;
        float weight = 0.0F;
        grid.each([&](std::size_t i, float u, float v) {
          if (grid.edges[i].inside < -0.02F && std::max(std::abs(u), std::abs(v)) < 0.98F) {
            corners += layers.coverage[i];
            cornerTotal += 1.0F;
          }
          average = average + layers.symbol[i] * layers.coverage[i];
          weight += layers.coverage[i];
        });
        if (corners < cornerTotal * 0.45F) {
          average = average * (1.0F / std::max(weight, 1.0F));
          layers.background = {.base = average, .dx = {}, .dy = {}};
          for (std::size_t i = 0; i < layers.symbol.size(); ++i) {
            layers.symbol[i] = mix(average, layers.symbol[i], layers.coverage[i]);
            layers.coverage[i] = 1.0F;
          }
          layers.hasBackground = true;
          layers.picture = true;
          measureTones(layers);
          return layers;
        }
      }
      layers = sampled(kFreeformExtent);
      measureTones(layers);
      return layers;
    }

    std::vector<float> blurred(const std::vector<float>& input, int size, float sigma) {
      const int radius = std::max(1, static_cast<int>(std::ceil(sigma * 2.5F)));
      std::vector<float> kernel(static_cast<std::size_t>(radius) + 1U);
      float sum = 0.0F;
      for (int i = 0; i <= radius; ++i) {
        kernel[static_cast<std::size_t>(i)] = std::exp(-static_cast<float>(i * i) / (2.0F * sigma * sigma));
        sum += kernel[static_cast<std::size_t>(i)] * (i == 0 ? 1.0F : 2.0F);
      }
      for (float& weight : kernel) {
        weight /= sum;
      }
      const auto width = static_cast<std::size_t>(size);
      std::vector<float> rows(input.size());
      for (int y = 0; y < size; ++y) {
        const float* const from = input.data() + at(0, y, size);
        float* const to = rows.data() + at(0, y, size);
        for (int x = 0; x < size; ++x) {
          float value = from[x] * kernel[0];
          for (int d = 1; d <= radius; ++d) {
            value += (from[std::max(x - d, 0)] + from[std::min(x + d, size - 1)]) * kernel[static_cast<std::size_t>(d)];
          }
          to[x] = value;
        }
      }
      // Whole rows at a time, in memory order.
      std::vector<float> result(input.size());
      for (int y = 0; y < size; ++y) {
        float* const to = result.data() + at(0, y, size);
        const float* const middle = rows.data() + at(0, y, size);
        for (std::size_t x = 0; x < width; ++x) {
          to[x] = middle[x] * kernel[0];
        }
        for (int d = 1; d <= radius; ++d) {
          const float* const above = rows.data() + at(0, std::max(y - d, 0), size);
          const float* const below = rows.data() + at(0, std::min(y + d, size - 1), size);
          const float weight = kernel[static_cast<std::size_t>(d)];
          for (std::size_t x = 0; x < width; ++x) {
            to[x] += (above[x] + below[x]) * weight;
          }
        }
      }
      return result;
    }

    // Dark tint, tint, light tint: keeps a one-color icon readable for any tint.
    Rgb duotone(const Rgb& tint, float tone) {
      const Rgb middle = withLuma(tint, std::clamp(luma(tint), 0.42F, 0.62F));
      return tone < 0.5F ? mix(middle * 0.16F, middle, tone * 2.0F)
                         : mix(middle, mix(middle, kWhite, 0.86F), tone * 2.0F - 1.0F);
    }

    struct Tile {
      Rgb color;
      float alpha = 1.0F;
    };

    // Picks the tile and symbol colors of one style.
    class Painter {
    public:
      Painter(const Layers& layers, const IconStyleOptions& options, DockIconStyle style)
          : m_layers(layers), m_style(style), m_tint{options.tint[0], options.tint[1], options.tint[2]},
            m_lightTheme(options.lightTheme) {
        const Rgb center = layers.background.value(0.0F, 0.0F);
        const float backgroundTone = layers.hasBackground ? luma(center) : 0.55F;
        // Every gray tile lands in a narrow band, so icons from different designers look like one set.
        m_grayTile = 0.27F + 0.42F * backgroundTone;
        const float symbolTone = (layers.low + layers.high) * 0.5F;
        m_symbolLighter = !layers.hasBackground || symbolTone >= backgroundTone || m_grayTile < 0.45F;
        // A white symbol on a colored tile hands its color to the symbol once the tile turns light or dark.
        const bool colored = layers.hasBackground && chroma(center) > 0.14F;
        m_recolorOnLight = layers.hasBackground || layers.low > 0.65F;
        m_keyOnLight = colored ? withLuma(center, std::min(luma(center), 0.52F)) : gray(0.17F);
        m_keyOnDark = colored ? withLuma(center, std::max(luma(center), 0.56F)) : gray(0.93F);
        m_colored = colored;
      }

      Tile tile(float u, float v) const {
        const float down = (v + 1.0F) * 0.5F;
        switch (m_style) {
        case DockIconStyle::Light:
          return {.color = mix(gray(1.0F), gray(0.885F), down)};
        case DockIconStyle::Dark:
          return {.color = mix(gray(0.235F), gray(0.095F), down)};
        case DockIconStyle::Grayscale:
          return {.color = gray(std::lerp(m_grayTile + 0.08F, m_grayTile - 0.09F, down))};
        case DockIconStyle::Clear:
          return {.color = kWhite, .alpha = std::lerp(0.30F, 0.17F, down) + (m_lightTheme ? 0.18F : 0.0F)};
        case DockIconStyle::Tinted:
          return {.color = duotone(m_tint, std::lerp(0.34F, 0.14F, down))};
        default:
          break;
        }
        if (!m_layers.hasBackground) {
          return {.color = mix(gray(0.985F), gray(0.855F), down)};
        }
        return {.color = m_layers.background.value(u, v)};
      }

      Rgba symbol(const Rgb& color, float coverage) const {
        // Position of this pixel in the symbol's own brightness range; flat symbols count as fully lit.
        const float range = m_layers.high - m_layers.low;
        const float detail = smoothstep(0.05F, 0.30F, range);
        const float position = range > 1e-3F ? saturate((luma(color) - m_layers.low) / range) : 1.0F;
        const float tone = std::lerp(1.0F, position, detail);
        const float neutral = 1.0F - smoothstep(0.10F, 0.28F, chroma(color));
        // Shaded artwork on a new tile may use its full range from dark to light.
        const float depth = m_layers.hasBackground ? 0.0F : smoothstep(0.30F, 0.75F, range);

        switch (m_style) {
        case DockIconStyle::Light: {
          if (m_layers.picture) {
            break;
          }
          const float washedOut = m_recolorOnLight ? neutral * smoothstep(0.55F, 0.85F, luma(color)) : 0.0F;
          return {.color = mix(color, m_keyOnLight, washedOut), .a = coverage};
        }
        case DockIconStyle::Dark: {
          if (m_layers.picture) {
            return {.color = color * 0.78F, .a = coverage};
          }
          if (!m_layers.hasBackground) {
            // Artwork with its own shading keeps it, only lifted off the dark tile.
            if (m_layers.high < 0.35F) {
              return {.color = mix(color, gray(0.93F), neutral), .a = coverage};
            }
            return {.color = withLuma(color, 0.20F + 0.80F * luma(color)), .a = coverage};
          }
          Rgb result = mix(color, gray(0.93F), neutral * (1.0F - smoothstep(0.18F, 0.48F, luma(color))));
          if (m_colored) {
            result = mix(result, m_keyOnDark, neutral * smoothstep(0.55F, 0.85F, luma(color)));
          }
          // Deep colors would sink into the dark tile.
          return {.color = luma(result) < 0.36F ? withLuma(result, 0.36F) : result, .a = coverage};
        }
        case DockIconStyle::Grayscale:
          if (m_layers.picture) {
            return {.color = gray(std::lerp(0.14F, 0.86F, position)), .a = coverage};
          }
          return {
              .color = gray(
                  m_symbolLighter
                      ? std::lerp(std::lerp(std::min(m_grayTile + 0.20F, 0.80F), 0.16F, depth), 0.975F, tone)
                      : std::lerp(0.09F, m_grayTile - 0.22F, detail * position)
              ),
              .a = coverage,
          };
        case DockIconStyle::Clear: {
          const float strength =
              m_layers.picture ? position * 0.85F : std::lerp(std::lerp(0.42F, 0.12F, depth), 0.96F, tone);
          return {.color = m_lightTheme ? gray(0.10F) : kWhite, .a = coverage * strength};
        }
        case DockIconStyle::Tinted:
          return {
              .color = duotone(
                  m_tint,
                  m_layers.picture ? std::lerp(0.12F, 0.92F, position)
                                   : std::lerp(std::lerp(0.52F, 0.40F, depth), 0.95F, tone)
              ),
              .a = coverage,
          };
        default:
          break;
        }
        return {.color = color, .a = coverage};
      }

    private:
      const Layers& m_layers;
      DockIconStyle m_style;
      Rgb m_tint;
      bool m_lightTheme;
      float m_grayTile = 0.5F;
      bool m_symbolLighter = true;
      Rgb m_keyOnLight;
      Rgb m_keyOnDark;
      bool m_colored = false;
      bool m_recolorOnLight = false;
    };

    // Straight-alpha "over".
    void blend(Rgba& under, const Rgb& color, float a) {
      a = saturate(a);
      const float alpha = a + under.a * (1.0F - a);
      if (alpha <= 1e-5F) {
        return;
      }
      under.color = (color * a + under.color * (under.a * (1.0F - a))) * (1.0F / alpha);
      under.a = alpha;
    }

    std::uint8_t toByte(float v) { return static_cast<std::uint8_t>(std::lround(saturate(v) * 255.0F)); }

  } // namespace

  DockIconStyle effectiveIconStyle(DockIconStyle style, bool lightTheme) noexcept {
    if (style == DockIconStyle::Automatic) {
      return lightTheme ? DockIconStyle::Light : DockIconStyle::Dark;
    }
    return style;
  }

  LoadedImageFile makeStyledIcon(const LoadedImageFile& source, int size, const IconStyleOptions& options) {
    const DockIconStyle style = effectiveIconStyle(options.style, options.lightTheme);
    if (style == DockIconStyle::Original
        || size <= 0
        || source.width <= 0
        || source.height <= 0
        || source.rgba.size()
            != static_cast<std::size_t>(source.width) * static_cast<std::size_t>(source.height) * 4U) {
      return {};
    }
    const Bounds bounds = solidBounds(source);
    if (bounds.width <= 0.0F || bounds.height <= 0.0F) {
      return {};
    }
    const Grid grid(size);
    const Layers layers = separate(source, bounds, grid);
    const Painter painter(layers, options, style);

    const float cell = static_cast<float>(size);
    const float glass = saturate(options.glass);
    const bool raised = !layers.picture;
    const std::vector<float> relief =
        raised ? blurred(layers.coverage, size, std::max(0.6F, cell * 0.009F)) : std::vector<float>{};
    const std::vector<float> shade = raised ? blurred(layers.coverage, size, cell * 0.022F) : std::vector<float>{};
    const int shadeDrop = static_cast<int>(std::lround(cell * 0.018F));

    LoadedImageFile result{
        .rgba = std::vector<std::uint8_t>(static_cast<std::size_t>(size) * static_cast<std::size_t>(size) * 4U),
        .width = size,
        .height = size,
        .sourceWidth = size,
        .sourceHeight = size,
    };
    for (int y = 0; y < size; ++y) {
      for (int x = 0; x < size; ++x) {
        const std::size_t i = at(x, y, size);
        const float u = grid.coordinates[static_cast<std::size_t>(x)];
        const float v = grid.coordinates[static_cast<std::size_t>(y)];
        const Edge& edge = grid.edges[i];
        const float mask = saturate(edge.inside * grid.tileHalf + 0.5F);
        if (mask <= 0.0F) {
          continue; // outside the tile
        }
        const Tile tile = painter.tile(u, v);
        Rgba out{.color = tile.color, .a = tile.alpha};

        // The symbol floats just above the tile: it casts a soft shadow and catches light on its upper edges.
        if (raised) {
          const float cast = shade[at(x, std::max(0, y - shadeDrop), size)] * (1.0F - layers.coverage[i]);
          blend(out, kBlack, cast * 0.26F * glass);
        }
        const Rgba symbol = painter.symbol(layers.symbol[i], layers.coverage[i]);
        blend(out, symbol.color, symbol.a);
        if (raised && layers.coverage[i] > 0.01F) {
          const float gx = relief[at(std::min(x + 1, size - 1), y, size)] - relief[at(std::max(x - 1, 0), y, size)];
          const float gy = relief[at(x, std::min(y + 1, size - 1), size)] - relief[at(x, std::max(y - 1, 0), size)];
          const float facing = (gx * 0.45F + gy * 0.89F) * cell * 0.018F;
          const float amount = saturate(std::abs(facing)) * layers.coverage[i] * glass;
          blend(out, facing > 0.0F ? kWhite : kBlack, amount * (facing > 0.0F ? 0.55F : 0.20F));
        }

        // Glass: a soft dome of light from above, a darker foot, and a bright rim where the edge bends the light.
        const float dome = smoothstep(0.30F, -1.05F, v + u * u * 0.22F);
        blend(out, kWhite, dome * 0.17F * glass);
        blend(out, kBlack, smoothstep(0.35F, 1.05F, v) * 0.10F * glass);
        const float lit = -(edge.nx * 0.42F + edge.ny * 0.91F);
        if (edge.inside < 0.25F) { // both fade to nothing further in
          const float bevel = std::exp(-square(std::max(edge.inside, 0.0F) / 0.085F));
          blend(out, lit > 0.0F ? kWhite : kBlack, bevel * std::abs(lit) * (lit > 0.0F ? 0.20F : 0.13F) * glass);
        }
        if (edge.inside < 0.08F) {
          const float rim = std::exp(-square((edge.inside - 0.016F) / 0.018F));
          const float rimLight = lit > 0.0F ? std::pow(lit, 1.3F) * 0.70F : std::pow(-lit, 1.6F) * 0.38F;
          blend(out, kWhite, rim * (0.10F + rimLight) * glass);
        }

        result.rgba[i * 4U] = toByte(out.color.r);
        result.rgba[i * 4U + 1U] = toByte(out.color.g);
        result.rgba[i * 4U + 2U] = toByte(out.color.b);
        result.rgba[i * 4U + 3U] = toByte(out.a * mask);
      }
    }
    return result;
  }

} // namespace shell::dock
