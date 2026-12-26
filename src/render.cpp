#include "render.h"
#include <QImageReader>
#include <QPainter>
#include <QSaveFile>
#include <algorithm>
#include <array>
#include <cmath>

QImage demo() {
  QImage image(":/default.jpg");
  if (image.isNull())
    qFatal("Unable to decode embedded default.jpg");
  return image;
}

QImage readImage(const QString &file, QString &error) {
  QImageReader reader(file);
  reader.setAutoTransform(true);
  auto image = reader.read();
  if (image.isNull())
    error = reader.errorString();
  image.setDevicePixelRatio(1);
  return image;
}

bool writeOutput(const Result &out, const QString &path, bool png,
                 QString &error) {
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly)) {
    error = f.errorString();
    return false;
  }
  bool ok =
      png ? out.png.save(&f, "PNG") : f.write(out.text) == out.text.size();
  if (!ok || !f.commit()) {
    error = f.errorString();
    return false;
  }
  return true;
}

namespace {
// Use a single color per glyph, independent of preview size and zoom.
QRgb gradientInk(const Colors &colors, double u) {
  const int last = std::clamp(colors.count, 2, 6) - 1;
  const double position = last * u / (u + (1 - u) * colors.gradient.bias);
  const int index = std::min(int(position), last - 1);
  const auto a = colors.stops[index], b = colors.stops[index + 1];
  const double f = position - index;
  // Approximate linear light to keep saturated color transitions bright.
  auto mix = [f](int m, int n) {
    return qRound(std::sqrt(m * m * (1 - f) + n * n * f));
  };
  return qRgb(mix(qRed(a), qRed(b)), mix(qGreen(a), qGreen(b)),
              mix(qBlue(a), qBlue(b)));
}

std::vector<QRgb> gradientInks(const Colors &colors, int cols, int rows) {
  const auto &g = colors.gradient;
  const double c = std::cos(g.angle), s = std::sin(g.angle);
  // Blend pixel and relative coordinates to keep a sweep visible on wide
  // screens.
  const double aspect = std::sqrt(cols / (2.0 * rows));
  auto sample = [&](double x, double y) {
    const double a = c * x + s * y, b = c * y - s * x;
    switch (g.shape) {
    case Gradient::Radial:
      return std::sqrt(a * a + 1.8 * b * b);
    case Gradient::Wave:
      return a + .2 * std::sin(g.twist * b);
    case Gradient::Spiral: {
      // Rotate progressively with radius, fading the twist at the center.
      const double r = std::sqrt(a * a + b * b + .012);
      return (a * std::cos(g.twist * r) + b * std::sin(g.twist * r)) / r;
    }
    default:
      return a;
    }
  };
  std::vector<double> field(cols * rows);
  for (int y = 0; y < rows; ++y) {
    double v = y / double(std::max(rows - 1, 1)) - g.center.y();
    for (int x = 0; x < cols; ++x) {
      double u = x / double(std::max(cols - 1, 1)) - g.center.x();
      field[y * cols + x] = sample(u * aspect, v / aspect);
    }
  }
  // Normalize over the actual canvas so all the chosen stops are represented.
  const auto [low, high] = std::minmax_element(field.begin(), field.end());
  const double span = std::max(*high - *low, 1e-12);
  std::vector<QRgb> inks(field.size());
  for (size_t i = 0; i < field.size(); ++i)
    inks[i] = gradientInk(colors, (field[i] - *low) / span);
  return inks;
}
struct Glyph {
  float density = 0;
  std::array<float, 6> shape{};
  std::array<unsigned char, 200> mask{};
};
// Measure the actual rasterized font so the matching and export use the same
// ink.
std::array<Glyph, 95> measure(int w) {
  int h = w * 2;
  std::array<Glyph, 95> glyphs{};
  QFont font("DejaVu Sans Mono");
  font.setPixelSize(qRound(w * 1.65));
  font.setBold(true);
  font.setStyleStrategy(QFont::NoSubpixelAntialias);
  float peak = 0;
  for (int n = 0; n < 95; ++n) {
    QImage tile(w, h, QImage::Format_ARGB32_Premultiplied);
    tile.fill(0);
    QPainter p(&tile);
    p.setFont(font);
    p.setPen(Qt::white);
    p.drawText(0, qRound(h * .79), QString(QChar(32 + n)));
    p.end();
    auto &g = glyphs[n];
    int count[6]{};
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        int k = (y * 3 / h) * 2 + x * 2 / w;
        auto a = qAlpha(tile.pixel(x, y));
        g.mask[y * w + x] = a;
        g.shape[k] += a;
        g.density += a;
        count[k]++;
      }
    g.density /= w * h;
    peak = std::max(peak, g.density);
    for (int k = 0; k < 6; k++)
      g.shape[k] = g.shape[k] / count[k] - g.density;
  }
  for (auto &g : glyphs) {
    g.density /= peak;
    for (float &v : g.shape)
      v *= .65f / peak;
  }
  return glyphs;
}
int match(const std::array<Glyph, 95> &glyphs, float mean, float *values) {
  if (mean < .012f)
    return 0;
  int best = 0;
  float low = 100;
  for (int k = 0; k < 6; k++)
    values[k] -= mean;
  for (int i = 0; i < 95; i++) {
    const auto &g = glyphs[i];
    float d = g.density - mean, score = 24 * d * d;
    if (score >= low)
      continue;
    for (int k = 0; k < 6; k++) {
      auto diff = values[k] - g.shape[k];
      score += diff * diff;
    }
    if (score < low) {
      low = score;
      best = i;
    }
  }
  return best;
}
} // namespace

Result render(const QImage &image, Options o) {
  Result out;
  const int W = o.size.width(), H = o.size.height(), w = o.cell, h = w * 2,
            cols = W / w, rows = H / h;
  const int left = (W - cols * w) / 2, top = (H - rows * h) / 2;
  const auto &colors = o.colors;
  const bool paper = colors.paper;
  const bool source = colors.mode == ColorMode::Source;
  const auto gradient = colors.mode == ColorMode::Gradient
                            ? gradientInks(colors, cols, rows)
                            : std::vector<QRgb>{};
  QRgb bg = paper                            ? 0xfffafaf5
            : colors.mode == ColorMode::Mono ? 0xff060606
                                             : 0xff05070a;
  out.original = QImage(o.size, QImage::Format_RGB32);
  out.original.fill(paper ? Qt::white : Qt::black);
  auto sz = QSizeF(image.size())
                .scaled(o.size, o.fit ? Qt::KeepAspectRatio
                                      : Qt::KeepAspectRatioByExpanding) *
            (o.zoom / 100.);
  auto coord = [](double delta, double shift) {
    return delta / 2 +
           std::clamp(shift, -std::abs(delta) / 2, std::abs(delta) / 2);
  };
  QPainter painter(&out.original);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);
  painter.drawImage(QRectF(QPointF(coord(W - sz.width(), W * o.offset.x()),
                                   coord(H - sz.height(), H * o.offset.y())),
                           sz),
                    image);
  painter.end();
  const int sw = cols * 2, sh = rows * 3;
  auto small = out.original.scaled(sw, sh, Qt::IgnoreAspectRatio,
                                   Qt::SmoothTransformation);
  auto pixel = reinterpret_cast<const QRgb *>(small.constBits());
  std::vector<float> L(sw * sh);
  for (int i = 0; i < sw * sh; i++)
    L[i] = (.25f * qRed(pixel[i]) + .65f * qGreen(pixel[i]) +
            .1f * qBlue(pixel[i])) /
           255;
  auto glyphs = measure(w);
  out.png = QImage(o.size, QImage::Format_RGB32);
  out.png.fill(bg);
  out.text.reserve((cols + 1) * rows);
  auto dest = reinterpret_cast<QRgb *>(out.png.bits());
  for (int y = 0; y < rows; y++) {
    if (y)
      out.text += '\n';
    for (int x = 0; x < cols; x++) {
      float values[6], avg = 0;
      int R = 0, G = 0, B = 0;
      for (int k = 0; k < 6; k++) {
        int u = x * 2 + k % 2, t = y * 3 + k / 2, i = t * sw + u;
        float l = L[i],
              mean = ((u ? L[i - 1] : l) + (u < sw - 1 ? L[i + 1] : l) +
                      (t ? L[i - sw] : l) + (t < sh - 1 ? L[i + sw] : l)) *
                     .25f;
        auto value = std::clamp((l + o.edge * .02f * (l - mean) - .5f) *
                                        o.contrast * .01f +
                                    .5f + o.brightness * .01f,
                                0.f, 1.f);
        values[k] = (paper != o.invert) ? 1 - value : value;
        avg += values[k];
        if (source) {
          R += qRed(pixel[i]);
          G += qGreen(pixel[i]);
          B += qBlue(pixel[i]);
        }
      }
      int n = match(glyphs, avg / 6, values);
      out.text += char(32 + n);
      if (!n)
        continue;
      QRgb fg = colors.solid;
      if (source) {
        const int peak = std::max({R, G, B});
        // Character density already encodes lightness. Preserve the hue
        // without applying the brightness a second time.
        fg = peak ? qRgb(R * 255 / peak, G * 255 / peak, B * 255 / peak)
                  : 0xffffffff;
      } else if (colors.mode == ColorMode::Mono)
        fg = 0xffffffff;
      else if (colors.mode == ColorMode::Gradient)
        fg = gradient[y * cols + x];
      auto blend = [](int a, int b, int opacity) {
        return b + (a - b) * opacity / 255;
      };
      for (int v = 0; v < h; v++) {
        auto line = dest + (top + y * h + v) * W + left + x * w;
        for (int u = 0; u < w; u++) {
          int a = glyphs[n].mask[v * w + u];
          line[u] = qRgb(blend(qRed(fg), qRed(bg), a),
                         blend(qGreen(fg), qGreen(bg), a),
                         blend(qBlue(fg), qBlue(bg), a));
        }
      }
    }
  }
  return out;
}
