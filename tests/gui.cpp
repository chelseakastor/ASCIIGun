#include "../src/fontbar.h"
#include "../src/window.h"
#include <QtWidgets>
#include <memory>

class ButtonEvents : public QObject {
public:
  int changes = 0;
  bool eventFilter(QObject *, QEvent *event) override {
    if (event->type() == QEvent::EnabledChange)
      changes++;
    return false;
  }
};

int main(int argc, char **argv) {
  QTemporaryDir tmp;
  if (!tmp.isValid())
    return 10;
  qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8());
  QApplication app(argc, argv);
  QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
#ifdef Q_OS_WIN
  QFontDatabase::addApplicationFont(":/DejaVuSansMono.ttf");
  QFontDatabase::addApplicationFont(":/DejaVuSansMono-Bold.ttf");
#endif
  // Every shape must color the same glyph grid reproducibly in two dimensions.
  Options opt;
  opt.size = QSize(256, 128);
  opt.colors.mode = ColorMode::Gradient;
  opt.colors.count = 6;
  opt.colors.gradient.angle = .85;
  opt.colors.gradient.twist = -8;
  QImage white(opt.size, QImage::Format_RGB32);
  white.fill(Qt::white);
  const auto baseline = render(white, Options{Colors{}, opt.size});
  QImage previousShape;
  for (auto shape :
       {Gradient::Linear, Gradient::Radial, Gradient::Wave, Gradient::Spiral}) {
    opt.colors.gradient.shape = shape;
    const auto sample = render(white, opt);
    if (sample.text != baseline.text || sample.png == previousShape ||
        sample.png != render(white, opt).png ||
        sample.png.copy(0, 0, 256, 8) == sample.png.copy(0, 120, 256, 8))
      return 29;
    previousShape = sample.png;
  }
  // Check all eight dot positions independently, including bottom dots 7 and 8.
  Options dotOptions;
  dotOptions.type.braille = true;
  dotOptions.size = QSize(6, 12);
  dotOptions.contrast = 100;
  dotOptions.brightness = dotOptions.edge = 0;
  const int bits[] = {1, 8, 2, 16, 4, 32, 64, 128};
  for (int i = 0; i < 8; i++) {
    QImage pattern(6, 12, QImage::Format_RGB32);
    pattern.fill(Qt::black);
    QPainter painter(&pattern);
    painter.fillRect((i % 2) * 3, (i / 2) * 3, 3, 3, Qt::white);
    painter.end();
    auto dots = render(pattern, dotOptions);
    if (QString::fromUtf8(dots.text) != QString(QChar(0x2800 + bits[i])) ||
        qRed(dots.png.pixel((i % 2) * 3 + 1, (i / 2) * 3 + 1)) < 100)
      return 35;
  }
  std::unique_ptr<QWidget> win(createWindow({}));
  win->resize(1360, 915);
  win->show();
  if (win->windowTitle() != "ASCIIGun" || win->windowIcon().isNull())
    return 4;
  auto button = [&](QString label) -> QPushButton * {
    for (auto *b : win->findChildren<QPushButton *>())
      if (b->accessibleName() == label)
        return b;
    qFatal("Missing action: %s", qPrintable(label));
  };
  auto sync = [&] {
    QElapsedTimer clock;
    clock.start();
    do {
      app.processEvents();
      if (clock.elapsed() > 15000)
        qFatal("Renderer timed out");
      QThread::msleep(3);
    } while (win->property("rendering").toBool());
    app.processEvents();
  };
  sync();
  auto copy = button("Copy");
  auto res = win->findChild<QComboBox *>("resolution");
  auto lang = win->findChild<QComboBox *>("language");
  auto choose = [&](int i) {
    res->setCurrentIndex(i);
    res->activated(i);
    sync();
  };
  auto pixels = win->screen()->size() * win->windowHandle()->devicePixelRatio();
  qInfo() << "Auto" << res->currentData().toSize() << "Display" << pixels;
  if (res->currentIndex() != 0 || res->currentData().toSize() != pixels)
    return 5;
  if (lang->currentData() != "en" || !win->findChild<QLabel *>("brand"))
    return 12;
  if (argc > 1 && !win->grab().save(QString::fromLocal8Bit(argv[1])))
    return 1;
  copy->click();
  const auto initial = app.clipboard()->text();
  auto inversion = button("Invert");
  auto face = win->findChild<QComboBox *>("typeface");
  auto bold = win->findChild<QPushButton *>("bold");
  auto dots = win->findChild<QPushButton *>("braille");
  auto add = win->findChild<QPushButton *>("addFont");
  auto previewArea = win->findChild<QWidget *>("preview");
  if (!face || !bold || !dots || !add || !bold->isChecked() ||
      dots->isChecked() || face->currentText() != "DejaVu Sans Mono" ||
      dots->mapTo(win.get(), QPoint(dots->width(), 0)).x() >= inversion->x())
    return 36;
  auto bar = dynamic_cast<FontBar *>(face->parentWidget());
  if (!bar || bar->importFile("missing.ttf"))
    return 37;
  const auto defaultView = previewArea->grab().toImage();
  bold->click();
  sync();
  if (defaultView == previewArea->grab().toImage())
    return 38;
  bold->click();
  face->setCurrentIndex(1);
  sync();
  if (defaultView == previewArea->grab().toImage())
    return 39;
  const auto oldCount = face->count();
  if (!bar->importFile("data/DejaVuSansMono.ttf") ||
      !bar->importFile("data/DejaVuSansMono.ttf") ||
      face->count() != oldCount + 1 || face->currentIndex() != oldCount)
    return 40;
  sync();
  copy->click();
  if (app.clipboard()->text().trimmed().isEmpty())
    return 41;
  dots->click();
  sync();
  copy->click();
  const auto dotText = app.clipboard()->text();
  if (face->isEnabled() || dotText.size() != initial.size())
    return 42;
  for (auto c : dotText)
    if (c != '\n' && (c.unicode() < 0x2800 || c.unicode() > 0x28ff))
      return 43;
  auto dotView = previewArea->grab().toImage();
  bold->click();
  sync();
  copy->click();
  if (previewArea->grab().toImage() == dotView ||
      app.clipboard()->text() != dotText)
    return 44;
  dots->click();
  sync();
  if (!face->isEnabled() || face->currentIndex() != oldCount)
    return 45;
  button("Reset")->click();
  sync();
  if (face->currentIndex() != 0 || !bold->isChecked() || dots->isChecked() ||
      defaultView != previewArea->grab().toImage())
    return 46;
  if (argc > 5) {
    dots->click();
    sync();
    if (!win->grab().save(QString::fromLocal8Bit(argv[5])))
      return 1;
    dots->click();
    sync();
  }
  inversion->click();
  sync();
  copy->click();
  if (app.clipboard()->text() == initial || !inversion->isChecked())
    return 13;
  inversion->click();
  sync();
  copy->click();
  if (app.clipboard()->text() != initial)
    return 14;
  for (auto s : win->findChildren<QSlider *>())
    s->setValue(s->minimum());
  inversion->click();
  button("Reset")->click();
  sync();
  copy->click();
  if (inversion->isChecked() || app.clipboard()->text() != initial)
    return 15;
  lang->setCurrentIndex(0);
  sync();
  if (button("Инвертировать") != inversion || button("Копировать") != copy)
    return 16;
  if (argc > 2 && !win->grab().save(QString::fromLocal8Bit(argv[2])))
    return 1;
  auto mode = win->findChild<QComboBox *>("colorMode");
  auto count = win->findChild<QComboBox *>("colorCount");
  auto solid = win->findChild<QPushButton *>("solidInk");
  auto shuffle = win->findChild<QPushButton *>("shuffle");
  auto chip = [&](int i) {
    return win->findChild<QPushButton *>("ink" + QString::number(i));
  };
  auto visibleColors = [&] {
    QStringList list;
    for (int i = 0; i < 6; i++)
      if (chip(i)->isVisible())
        list.append(chip(i)->property("hex").toString());
    return list;
  };
  auto pick = [&](QPushButton *swatch, QColor value, bool accept) {
    QTimer::singleShot(40, [&] {
      auto dlg = qobject_cast<QColorDialog *>(app.activeModalWidget());
      if (!dlg)
        qFatal("Missing color picker");
      dlg->setCurrentColor(value);
      if (swatch->property("hex").toString() != value.name().toUpper())
        qFatal("Color preview did not update");
      if (accept)
        dlg->accept();
      else
        dlg->reject();
    });
    swatch->click();
    sync();
  };
  if (!mode || mode->count() != 4 || mode->currentText() != "Градиент" ||
      mode->mapTo(win.get(), QPoint()).y() !=
          res->mapTo(win.get(), QPoint()).y() ||
      solid->isVisible() || !count->isVisible() || !shuffle->isVisible() ||
      visibleColors() !=
          QStringList{"#FF65B1", "#9673FF", "#4CE6FF", "#FFBC69"})
    return 17;
  mode->setCurrentIndex(0);
  sync();
  if (solid->isVisible() || count->isVisible() || shuffle->isVisible())
    return 34;
  mode->setCurrentIndex(1);
  sync();
  if (solid->isVisible() || count->isVisible() || !visibleColors().isEmpty())
    return 18;
  mode->setCurrentIndex(2);
  sync();
  if (!solid->isVisible() || shuffle->isVisible() || !visibleColors().isEmpty())
    return 19;
  pick(solid, QColor("#22aaee"), true);
  pick(solid, Qt::red, false);
  if (solid->property("hex") != "#22AAEE")
    return 20;
  mode->setCurrentIndex(3);
  sync();
  if (solid->isVisible() || !shuffle->isVisible() || !count->isVisible() ||
      shuffle->width() != shuffle->height() || count->count() != 5)
    return 21;
  for (int i = 2; i <= 6; i++) {
    count->setCurrentIndex(i - 2);
    sync();
    if (count->currentData() != i || visibleColors().size() != i)
      return 22;
  }
  if (argc > 4 && !win->grab().save(QString::fromLocal8Bit(argv[4])))
    return 1;
  pick(chip(5), QColor("#FA73AE"), true);
  for (int n : {2, 6}) {
    count->setCurrentIndex(n - 2);
    sync();
    const auto preview = win->findChild<QWidget *>("preview");
    const auto firstFrame = preview->grab().toImage();
    QStringList before = visibleColors();
    if (n == 6 && before.last() != "#FA73AE")
      return 23;
    shuffle->click();
    sync();
    QStringList after = visibleColors();
    if (before == after)
      return 24;
    const auto secondFrame = preview->grab().toImage();
    if (firstFrame == secondFrame)
      return 30;
    shuffle->click();
    sync();
    auto undo = win->findChild<QShortcut *>("undoShuffle");
    if (!undo || undo->key() != QKeySequence("Ctrl+Z"))
      return 31;
    undo->activated();
    sync();
    if (visibleColors() != after || preview->grab().toImage() != secondFrame)
      return 32;
    undo->activated();
    sync();
    if (visibleColors() != before || preview->grab().toImage() != firstFrame)
      return 33;
    before.sort();
    after.sort();
    if (before != after)
      return 25;
  }
  copy->click();
  if (app.clipboard()->text() != initial)
    return 26;
  mode->setCurrentIndex(2);
  sync();
  if (solid->property("hex") != "#22AAEE")
    return 27;
  button("Сбросить")->click();
  sync();
  if (mode->currentIndex() != 3 || !count->isVisible() || solid->isVisible() ||
      count->currentData() != 4)
    return 28;
  lang->setCurrentIndex(1);
  sync();
  if (button("Copy") != copy ||
      button("Open")->shortcut() != QKeySequence("Ctrl+O"))
    return 6;
  QTimer::singleShot(100, [&] {
    auto d = qobject_cast<QDialog *>(app.activeModalWidget());
    if (!d || d->windowTitle() != "Custom resolution")
      qFatal("Missing size dialog");
    d->findChild<QSpinBox *>("width")->setValue(1377);
    d->findChild<QSpinBox *>("height")->setValue(791);
    if (argc > 3)
      d->grab().save(QString::fromLocal8Bit(argv[3]));
    d->findChild<QPushButton *>("primary")->click();
  });
  choose(1);
  copy->click();
  auto custom = app.clipboard()->text().split('\n');
  if (custom.size() != 65 || custom.at(0).size() != 229 ||
      res->currentData().toSize() != QSize(1377, 791))
    return 7;
  QTimer::singleShot(
      0, [&] { qobject_cast<QDialog *>(app.activeModalWidget())->reject(); });
  choose(1);
  if (res->currentData().toSize() != QSize(1377, 791))
    return 8;
  win.reset(createWindow({}));
  win->show();
  sync();
  copy = button("Copy");
  res = win->findChild<QComboBox *>("resolution");
  if (res->currentData().toSize() != QSize(1377, 791))
    return 9;
  win->findChild<QComboBox *>("language")->setCurrentIndex(0);
  choose(0);
  choose(res->findData(QSize(2560, 1080)));
  copy->click();
  auto lines = app.clipboard()->text().split('\n');
  if (lines.size() != 90 || lines.first().size() != 426)
    return 2;
  ButtonEvents events;
  for (auto b : win->findChildren<QPushButton *>())
    b->installEventFilter(&events);
  for (auto slider : win->findChildren<QSlider *>())
    if (slider->maximum() == 500)
      slider->setValue(190);
  sync();
  copy->click();
  QString previous = app.clipboard()->text();
  auto view = win->findChild<QWidget *>("preview");
  auto mouse = [&](QEvent::Type type, int x) {
    QMouseEvent event(type, QPointF(x, 100), QPointF(x, 100),
                      type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton
                                                         : Qt::LeftButton,
                      Qt::NoModifier);
    app.sendEvent(view, &event);
  };
  mouse(QEvent::MouseButtonPress, 40);
  for (int i = 1; i <= 60; i++)
    mouse(QEvent::MouseMove, 40 + 3 * i);
  mouse(QEvent::MouseButtonRelease, 220);
  copy->click();
  sync();
  QString queued = app.clipboard()->text();
  copy->click();
  if (events.changes || queued == previous || queued != app.clipboard()->text())
    return 11;
  button("Оригинал")->click();
  button("100%")->click();
  QImage img(100, 50, QImage::Format_RGB32);
  img.fill(Qt::white);
  app.clipboard()->setImage(img);
  button("Вставить")->click();
  for (auto c : win->findChildren<QComboBox *>())
    if (c->accessibleName() == "Размер символа")
      c->setCurrentIndex(0);
  sync();
  copy->click();
  auto text = app.clipboard()->text();
  if (text.size() != 641 * 135 - 1 || text.contains(' ') ||
      text.count('\n') != 134)
    return 3;
  button("Сбросить")->click();
  sync();
  return 0;
}
