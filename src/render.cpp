#include "render.h"
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QSaveFile>
#include <algorithm>
#include <array>
#include <cmath>

QImage demo() {
  QImage image(2560, 1080, QImage::Format_RGB32);
  image.fill(QColor("#030711"));
  QPainter p(&image);
  p.setRenderHint(QPainter::Antialiasing);
  QRandomGenerator rng(123);
  for (int i = 0; i < 2300; ++i) {
    auto x = rng.bounded(2560), y = rng.bounded(1080);
    int r = 1 + int(7 * std::pow(rng.generateDouble(), 5));
    QColor c(219, 246, 255, 90 + rng.bounded(165));
    p.fillRect(x, y, r, r, c);
    if (r == 7 && i % 4 == 0) {
      p.fillRect(x - 13, y + 2, 33, 3, c);
      p.fillRect(x + 2, y - 13, 3, 33, c);
    }
  }
  p.translate(1280, 540);
  p.rotate(-15);
  auto rings = [&](int angle) {
    for (int i = 472; i < 1010; i += 3) {
      if ((i > 740 && i < 790) || (i > 908 && i < 931))
        continue;
      p.setOpacity((.3 + rng.generateDouble() * .65) * (i < 574   ? .4
                                                        : i > 936 ? .6
                                                                  : 1.));
      p.setPen(QPen(i > 765 ? QColor("#85d5ff") : QColor("#ffe6c3"), 3));
      p.drawArc(QRectF(-i, -i * .21, 2 * i, i * .42), angle * 16, 180 * 16);
    }
    p.setOpacity(1);
  };
  rings(0);
  p.save();
  QPainterPath path;
  path.addEllipse(QPointF(0, 0), 390, 390);
  p.setClipPath(path);
  p.fillRect(-400, -400, 800, 800, QColor("#e7b778"));
  for (int y = -500; y < 400; y += 4) {
    p.setOpacity(.13 + rng.generateDouble() * .17 + .12 * std::sin(y / 17.));
    p.setPen(
        QPen(y < -175 || y > 160 ? QColor("#17324f") : QColor("#fff4d8"), 5));
    p.drawArc(QRect(-410, y - 85, 820, 170), 180 * 16, 180 * 16);
  }
  p.setOpacity(1);
  QRadialGradient grad(-195, -233, 570);
  grad.setColorAt(0, QColor(255, 244, 227, 240));
  grad.setColorAt(.5, QColor(241, 194, 163, 25));
  grad.setColorAt(.86, QColor(3, 8, 27, 249));
  grad.setColorAt(1, QColor(12, 25, 50));
  p.fillRect(-400, -400, 800, 800, grad);
  p.restore();
  rings(180);
  p.end();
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
  const bool paper = o.palette == 4;
  const QRgb ink[] = {0xffe6f0ff, 0xffffffff, 0xff78ffa3,
                      0xffffbf63, 0xff0a0c11, 0xff89caff};
  QRgb bg = paper ? 0xfffafaf5 : 0xff05070a;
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
        values[k] = paper ? 1 - value : value;
        avg += values[k];
        if (o.palette == 1) {
          R += qRed(pixel[i]);
          G += qGreen(pixel[i]);
          B += qBlue(pixel[i]);
        }
      }
      int n = match(glyphs, avg / 6, values);
      out.text += char(32 + n);
      if (!n)
        continue;
      QRgb fg = ink[o.palette];
      if (o.palette == 1) {
        int m = std::max({1, R, G, B});
        fg = qRgb(R * 255 / m, G * 255 / m, B * 255 / m);
      }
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
