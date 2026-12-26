#pragma once
#include <QImage>
#include <QPointF>

struct Options {
  QSize size{2560, 1080};
  int cell = 5, palette = 0, contrast = 112, brightness = 0, edge = 45,
      zoom = 100;
  bool fit = false;
  QPointF offset;
};
struct Result {
  QImage png, original;
  QByteArray text;
};
QImage demo();
QImage readImage(const QString &file, QString &error);
Result render(const QImage &image, Options options);
bool writeOutput(const Result &out, const QString &path, bool png,
                 QString &error);
