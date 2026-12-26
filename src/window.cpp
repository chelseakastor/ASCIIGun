#include "window.h"
#include "colorbar.h"
#include "fontbar.h"
#include "render.h"
#include "resolution.h"
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>

namespace {
const char sheet[] = R"(
QWidget#studio, QDialog#sizeDialog {background-color:#14171d;}
QWidget#studio QSpinBox {background:#20242d; border:1px solid #394355;padding:8px 10px;border-radius:6px;min-width:110px;}
QWidget#studio QSpinBox:focus {border-color:#90caff;}
QWidget#studio QComboBox#language {padding:7px 26px 7px 12px;min-width:24px;}
QWidget#studio QWidget {font-family:"Noto Sans","Segoe UI",sans-serif;font-size:14px;color:#e3e8f0;}
QWidget#studio QLabel, QWidget#studio QSlider {background:transparent;border:0;}
QWidget#studio QLabel#brand {font-size:21px;font-weight:750;color:#f3f6fc;}
QWidget#studio QLabel#muted {font-size:13px;color:#a6b1c2;}
QWidget#studio QLabel#stats {font:13px "DejaVu Sans Mono";color:#a6b1c2;}
QWidget#studio QLabel#caption {font-size:13px;font-weight:500;color:#bdc6d5;}
QWidget#studio QLabel#value {font:13px "DejaVu Sans Mono";color:#98ccff;}
QWidget#studio QPushButton, QWidget#studio QComboBox {
  background:#20242d; border:1px solid #343b48; border-radius:7px;
  min-height:20px; padding:7px 13px;
}
QWidget#studio QPushButton#tool {background:transparent; border-color:transparent; padding:6px 9px;}
QWidget#studio QComboBox {padding:8px 32px 8px 12px;}
QWidget#studio QComboBox#typeface {padding:6px 26px 6px 10px;}
QWidget#studio QPushButton#bold, QWidget#studio QPushButton#addFont {padding:0px;min-height:0px;font-size:17px;font-weight:800;}
QWidget#studio QPushButton#braille {padding:5px 10px;}
QWidget#studio QPushButton#bold:checked, QWidget#studio QPushButton#braille:checked {background:#233b56;border-color:#5386ba;color:#aad7ff;}
QWidget#studio QComboBox#typeface:disabled {color:#8491a4;}
QWidget#studio QComboBox#colorCount {padding:6px 26px 6px 10px;}
QWidget#studio QPushButton[chip="true"] {padding:0px;min-height:0px;font:13px "DejaVu Sans Mono";}
QWidget#studio QPushButton[chip="true"]:hover {border-color:#90caff;}
QWidget#studio QPushButton#shuffle {min-width:34px;max-width:34px;min-height:34px;max-height:34px;padding:0px;}
QWidget#studio QComboBox::drop-down {width:32px;border:0;background:transparent;}
QWidget#studio QComboBox::down-arrow {image:url(:/down.svg);width:16px;height:16px;}
QWidget#studio QComboBox QAbstractItemView {background:#20242d; color:#f0f3f9;border:1px solid #394355; selection-color:white;selection-background-color:#344b6b;outline:none;}
QWidget#studio QPushButton:hover, QWidget#studio QPushButton#tool:hover,QWidget#studio QComboBox:hover {background:#2b3240;border-color:#485467;}
QWidget#studio QPushButton:focus,QWidget#studio QComboBox:focus {border-color:#76b9ff;}
QWidget#studio QPushButton#tool:checked {background:#233b56;color:#a8d7ff;border-color:#395b80;}
QWidget#studio QPushButton#primary {background:#90caff;color:#0c1c2e;border-color:#90caff;font-weight:650;}
QWidget#studio QPushButton#primary:hover {background:#b3dcff;}
QWidget#studio QPushButton:pressed,QWidget#studio QPushButton#primary:pressed {background:#426386;color:white;}
QWidget#studio QPushButton:disabled,QWidget#studio QPushButton#primary:disabled {background:#1b2028;color:#8e99a7;border-color:#333844;}
QWidget#studio QSlider::groove:horizontal {height:4px;background:#37404e;border-radius:2px;}
QWidget#studio QSlider::sub-page:horizontal {background:#84bdff;border-radius:2px;}
QWidget#studio QSlider::handle:horizontal {background:#cae4ff;width:12px;border:1px solid #8cc4ff;border-radius:7px;margin:-5px 0;}
QWidget#studio QSlider::handle:horizontal:hover,QWidget#studio QSlider::handle:horizontal:focus {background:white;border-color:#449dff;}
QWidget#studio QFrame#rule {background:#303641;border:none;}
)";

class Preview : public QWidget {
public:
  QImage image;
  bool actual = false;
  QPoint pan;
  std::function<void(QPointF)> moveFrame;
  QRect rectImage;
  QPoint anchor;
  Preview() {
    setMinimumSize(360, 190);
    setObjectName("preview");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::OpenHandCursor);
  }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath frame;
    frame.addRoundedRect(QRectF(rect()), 10, 10);
    p.setClipPath(frame);
    p.fillRect(rect(), QColor("#090c11"));
    if (image.isNull())
      return;
    auto sz = actual ? image.size()
                     : image.size().scaled(size(), Qt::KeepAspectRatio);
    auto lim = [](int a, int d) {
      int m = std::max(0, d / 2);
      return std::clamp(a, -m, m);
    };
    pan = QPoint(lim(pan.x(), sz.width() - width()),
                 lim(pan.y(), sz.height() - height()));
    rectImage = QRect(QPoint(), sz);
    rectImage.moveCenter(rect().center() + pan);
    if (!actual && sz.width() < image.width())
      p.drawImage(rectImage.topLeft(), image.scaled(sz, Qt::IgnoreAspectRatio,
                                                    Qt::SmoothTransformation));
    else
      p.drawImage(rectImage, image);
    p.setClipping(false);
    p.setPen(QColor("#303641"));
    p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 10, 10);
  }
  void mousePressEvent(QMouseEvent *e) override {
    anchor = e->position().toPoint();
    setCursor(Qt::ClosedHandCursor);
  }
  void mouseReleaseEvent(QMouseEvent *) override {
    setCursor(Qt::OpenHandCursor);
  }
  void mouseMoveEvent(QMouseEvent *e) override {
    if (!(e->buttons() & Qt::LeftButton) || rectImage.isEmpty())
      return;
    QPoint delta = e->position().toPoint() - anchor;
    anchor += delta;
    if (actual) {
      pan += delta;
      update();
    } else
      moveFrame({delta.x() / double(rectImage.width()),
                 delta.y() / double(rectImage.height())});
  }
};

class Window : public QWidget {
  Language t;
  ResolutionBox *resolution = nullptr;
  QComboBox *language = new QComboBox;
  QPushButton *load, *clip, *reset, *invert;
  QLabel *shortcuts;
  QLabel *titles[8]{};
  bool demoSource = true;
  enum class Action { Copy, Txt, Png };
  QList<Action> pending;
  QImage source;
  QString path;
  Result result;
  QFutureWatcher<Result> watcher;
  bool busy = false, dirty = false;
  Options opt;
  Preview *preview = new Preview;
  QLabel *fileName = new QLabel, *stats = new QLabel, *hint = new QLabel;
  QPushButton *original, *actual, *png, *txt, *copy;
  QComboBox *cell, *fit;
  FontBar *lettering = new FontBar(t);
  ColorBar *palette = new ColorBar(t);
  QSlider *contrast, *brightness, *edge, *zoom;

  void updateLabel() {
    QString name = path.isEmpty()
                       ? (demoSource ? QStringLiteral("default.jpg")
                                     : t("Буфер обмена", "Clipboard"))
                       : QFileInfo(path).fileName();
    fileName->setText(fontMetrics().elidedText(name, Qt::ElideMiddle, 200));
    fileName->setToolTip(name);
  }
  void updateStats() {
    if (result.png.isNull())
      return;
    const auto w = result.png.width(), h = result.png.height();
    stats->setText(t("%1 × %2 px    /    %3 × %4 знаков",
                     "%1 × %2 px    /    %3 × %4 characters")
                       .arg(w)
                       .arg(h)
                       .arg(w / opt.cell)
                       .arg(h / (2 * opt.cell)));
  }
  void translate() {
    auto button = [](QPushButton *b, QString label) {
      auto key = b->shortcut();
      b->setText(" " + label);
      b->setAccessibleName(label);
      b->setShortcut(key);
    };
    button(load, t("Открыть", "Open"));
    button(clip, t("Вставить", "Paste"));
    button(copy, t("Копировать", "Copy"));
    button(original, t("Оригинал", "Original"));
    button(invert, t("Инвертировать", "Invert"));
    button(reset, t("Сбросить", "Reset"));
    language->setAccessibleName(t("Язык", "Language"));
    language->setToolTip("Русский / English");
    auto names = QStringList{t("Разрешение PNG", "PNG resolution"),
                             t("Размер символа", "Cell size"),
                             t("Палитра PNG", "PNG palette"),
                             t("Кадрирование", "Framing"),
                             t("Контраст", "Contrast"),
                             t("Яркость", "Brightness"),
                             t("Усиление контуров", "Edge enhancement"),
                             t("Увеличение", "Zoom")};
    const QList<QWidget *> controls{resolution, cell,       palette, fit,
                                    contrast,   brightness, edge,    zoom};
    for (int i = 0; i < 8; i++) {
      titles[i]->setText(names[i]);
      controls[i]->setAccessibleName(names[i]);
    }
    resolution->translate();
    auto items = [](QComboBox *box, const QStringList &names) {
      for (int i = 0; i < names.size(); i++)
        box->setItemText(i, names.at(i));
    };
    items(cell, {t("4 × 8   ·   Максимум", "4 × 8   ·   Maximum"),
                 t("5 × 10   ·   Детально", "5 × 10   ·   Detailed"),
                 t("6 × 12   ·   Средне", "6 × 12   ·   Medium"),
                 t("8 × 16   ·   Крупно", "8 × 16   ·   Large"),
                 t("10 × 20   ·   Плакат", "10 × 20   ·   Poster")});
    palette->translate();
    lettering->translate();
    items(fit, {t("Заполнить экран", "Fill frame"),
                t("Вместить целиком", "Fit entire image")});
    hint->setText(t("Перетащи фото в окно или вставь из буфера.",
                    "Drop an image here or paste from the clipboard."));
    shortcuts->setText(
        t("Ctrl+O   Открыть     ·     Ctrl+S   PNG     ·     Пробел   Сравнить",
          "Ctrl+O   Open     ·     Ctrl+S   PNG     ·     Space   Compare"));
    updateLabel();
    updateStats();
  }
  void showEvent(QShowEvent *e) override {
    QWidget::showEvent(e);
    if (auto handle = windowHandle()) {
      connect(handle, &QWindow::screenChanged, resolution,
              &ResolutionBox::updateScreen, Qt::UniqueConnection);
      resolution->updateScreen();
    }
  }
  bool event(QEvent *e) override {
    bool handled = QWidget::event(e);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    if (e->type() == QEvent::DevicePixelRatioChange && resolution)
      QTimer::singleShot(0, resolution, &ResolutionBox::updateScreen);
#endif
    return handled;
  }
  // An export requested during a drag must use the final frame. Keep the
  // toolbar interactive instead of toggling its enabled state for every job.
  void request(Action action) {
    if (busy) {
      if (!pending.contains(action))
        pending.append(action);
      return;
    }
    if (action == Action::Copy) {
      QApplication::clipboard()->setText(QString::fromUtf8(result.text));
      hint->setText(
          opt.type.braille
              ? t("Символы Брайля скопированы", "Braille patterns copied")
              : t("Текст ASCII скопирован", "ASCII text copied"));
    } else
      save(action == Action::Png);
  }
  void display() {
    preview->image = original->isChecked() ? result.original : result.png;
    preview->update();
  }
  void refresh() {
    opt.size = resolution->output();
    opt.invert = invert->isChecked();
    opt.cell = cell->currentData().toInt();
    opt.colors = palette->colors();
    opt.type = lettering->selected();
    opt.fit = fit->currentIndex() == 1;
    opt.contrast = contrast->value();
    opt.brightness = brightness->value();
    opt.edge = edge->value();
    opt.zoom = zoom->value();
    QSizeF scaled =
        QSizeF(source.size())
            .scaled(opt.size, opt.fit ? Qt::KeepAspectRatio
                                      : Qt::KeepAspectRatioByExpanding) *
        (opt.zoom / 100.);
    auto bound = [](double &v, double ratio) {
      double d = std::abs(1 - ratio) / 2;
      v = std::clamp(v, -d, d);
    };
    bound(opt.offset.rx(), scaled.width() / opt.size.width());
    bound(opt.offset.ry(), scaled.height() / opt.size.height());
    if (busy) {
      dirty = true;
      return;
    }
    busy = true;
    dirty = false;
    setProperty("rendering", true);
    watcher.setFuture(QtConcurrent::run(
        [img = source, o = opt]() { return ::render(img, o); }));
  }
  void finished() {
    busy = false;
    if (dirty) {
      refresh();
      return;
    }
    result = watcher.result();
    display();
    setProperty("rendering", false);
    updateStats();
    const auto requests = std::exchange(pending, {});
    for (auto action : requests)
      request(action);
  }
  void take(QImage img, const QString &file = {}, bool isDemo = false) {
    if (img.isNull())
      return;
    img.setDevicePixelRatio(1);
    source = img;
    path = file;
    demoSource = isDemo;
    updateLabel();
    opt.offset =
        demoSource && fit->currentIndex() == 0 ? demoOffset() : QPointF{};
    preview->pan = {};
    zoom->setValue(Options{}.zoom);
    original->setChecked(false);
    actual->setChecked(false);
    refresh();
  }
  void open(const QString &file) {
    if (file.isEmpty())
      return;
    QString err;
    auto img = readImage(file, err);
    if (img.isNull()) {
      QMessageBox::warning(this, t("Ошибка чтения", "Read error"), err);
      return;
    }
    take(img, file);
  }
  void paste(const QMimeData *mime) {
    if (mime->hasUrls() && !mime->urls().empty() &&
        mime->urls().first().isLocalFile()) {
      open(mime->urls().first().toLocalFile());
      return;
    }
    if (mime->hasImage()) {
      auto img = qvariant_cast<QImage>(mime->imageData());
      if (!img.isNull()) {
        take(img);
        return;
      }
    }
    hint->setText(t("В буфере нет изображения", "No image on the clipboard"));
  }
  void dragEnterEvent(QDragEnterEvent *e) override {
    if (e->mimeData()->hasUrls() || e->mimeData()->hasImage())
      e->acceptProposedAction();
  }
  void dropEvent(QDropEvent *e) override {
    paste(e->mimeData());
    e->acceptProposedAction();
  }
  void save(bool isPng) {
    if (busy)
      return;
    QString ext = isPng ? "png" : "txt";
    const QString kind = opt.type.braille ? "braille" : "ascii";
    QString base =
        path.isEmpty() ? kind : QFileInfo(path).completeBaseName() + "-" + kind;
    QString suggested = QString("%1-%2x%3.%4")
                            .arg(base)
                            .arg(result.png.width())
                            .arg(result.png.height())
                            .arg(ext);
    QFileDialog dialog(this, t("Сохранить результат", "Save output"), suggested,
                       isPng              ? "PNG (*.png)"
                       : opt.type.braille ? "Unicode UTF-8 (*.txt)"
                                          : "ASCII (*.txt)");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(ext);
    if (!dialog.exec())
      return;
    auto dest = dialog.selectedFiles().value(0);
    if (dest.isEmpty())
      return;
    if (!path.isEmpty() && QFileInfo(dest) == QFileInfo(path)) {
      QMessageBox::warning(this, t("Экспорт", "Export"),
                           t("Выбери другое имя, чтобы сохранить оригинал.",
                             "Choose another name to keep the original file."));
      return;
    }
    QString err;
    if (!writeOutput(result, dest, isPng, err))
      QMessageBox::warning(this, t("Ошибка записи", "Write error"), err);
    else
      hint->setText(t("Сохранено   ·   ", "Saved   ·   ") +
                    fontMetrics().elidedText(QFileInfo(dest).fileName(),
                                             Qt::ElideMiddle, 300));
  }

public:
  Window(const QString &file, QString lang) {
    t.set(lang.isEmpty() ? savedLanguage() : lang);
    setWindowTitle("ASCIIGun");
    setAcceptDrops(true);
    setObjectName("studio");
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(sheet);
    setWindowIcon(QIcon(":/asciigun.svg"));
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(22, 16, 22, 14);
    root->setSpacing(12);
    auto row = [&]() {
      auto l = new QHBoxLayout;
      l->setSpacing(10);
      root->addLayout(l);
      return l;
    };
    auto separator = [](QHBoxLayout *r) {
      auto line = new QFrame;
      line->setObjectName("rule");
      line->setFixedSize(1, 22);
      r->addSpacing(6);
      r->addWidget(line);
      r->addSpacing(6);
    };
    auto button = [](QHBoxLayout *r, QString text, QString icon,
                     QString key = {}) {
      auto b = new QPushButton(QIcon(":/" + icon + ".svg"), " " + text);
      b->setIconSize(QSize(17, 17));
      b->setAccessibleName(text);
      b->setAutoDefault(false);
      r->addWidget(b);
      if (!key.isEmpty()) {
        b->setShortcut(QKeySequence(key));
        b->setToolTip(key);
      }
      return b;
    };
    auto header = row();
    auto mark = new QLabel;
    mark->setPixmap(windowIcon().pixmap(QSize(34, 34), devicePixelRatioF()));
    mark->setObjectName("mark");
    header->addWidget(mark);
    auto name = new QLabel("ASCIIGun");
    name->setObjectName("brand");
    header->addWidget(name);
    for (auto l : {fileName, stats, hint}) {
      l->setObjectName("muted");
      l->setTextFormat(Qt::PlainText);
    }
    separator(header);
    auto fileIcon = new QLabel;
    fileIcon->setPixmap(
        QIcon(":/file.svg").pixmap(QSize(17, 17), devicePixelRatioF()));
    header->addWidget(fileIcon);
    fileName->setMinimumWidth(0);
    fileName->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    header->addWidget(fileName);
    header->addStretch();
    language->setObjectName("language");
    language->addItem("RU", "ru");
    language->addItem("EN", "en");
    language->setItemData(0, "Русский", Qt::ToolTipRole);
    language->setItemData(1, "English", Qt::ToolTipRole);
    language->setCurrentIndex(t.english ? 1 : 0);
    language->setView(new QListView);
    header->addWidget(language);
    separator(header);
    load = button(header, "", "load", "Ctrl+O");
    clip = button(header, "", "paste", "Ctrl+V");
    separator(header);
    copy = button(header, "", "copy", "Ctrl+C");
    txt = button(header, "TXT", "save", "Ctrl+Shift+S");
    png = button(header, "PNG", "export", "Ctrl+S");
    png->setObjectName("primary");
    root->addWidget(preview, 1);
    auto tools = row();
    original = button(tools, "", "compare", "Space");
    actual = button(tools, "100%", "zoom", "Ctrl+1");
    original->setCheckable(true);
    actual->setCheckable(true);
    stats->setObjectName("stats");
    separator(tools);
    stats->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    tools->addWidget(stats, 1);
    tools->addWidget(lettering);
    lettering->changed = [this] {
      original->setChecked(false);
      refresh();
    };
    separator(tools);
    invert = button(tools, "", "invert", "Ctrl+I");
    invert->setCheckable(true);
    reset = button(tools, "", "reset");
    for (auto b : {original, actual, invert, reset})
      b->setObjectName("tool");
    auto rule = new QFrame;
    rule->setObjectName("rule");
    rule->setFixedHeight(1);
    root->addWidget(rule);
    auto grid = new QGridLayout;
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(9);
    root->addLayout(grid);
    auto combo = [&](int n, QWidget *c) {
      auto title = titles[n] = new QLabel;
      title->setObjectName("caption");
      if (auto box = qobject_cast<QComboBox *>(c))
        box->setView(new QListView);
      grid->addWidget(title, 0, n);
      grid->addWidget(c, 1, n);
      grid->setColumnStretch(n, 1);
    };
    resolution = new ResolutionBox(t);
    combo(0, resolution);
    cell = new QComboBox;
    combo(1, cell);
    for (auto w : {4, 5, 6, 8, 10})
      cell->addItem("", w);
    cell->setCurrentIndex(cell->findData(Options{}.cell));
    combo(2, palette);
    grid->addWidget(palette->gradientRow(), 2, 0, 1, 4);
    palette->changed = [this] {
      original->setChecked(false);
      refresh();
    };
    fit = new QComboBox;
    combo(3, fit);
    fit->addItems({"", ""});
    fit->setCurrentIndex(Options{}.fit);
    auto slider = [&](int n, int low, int high, int start) {
      auto bar = new QHBoxLayout;
      auto title = titles[n + 4] = new QLabel;
      title->setObjectName("caption");
      bar->addWidget(title);
      bar->addStretch();
      auto value = new QLabel;
      value->setObjectName("value");
      bar->addWidget(value);
      grid->setRowMinimumHeight(2, 5);
      grid->addLayout(bar, 3, n);
      auto s = new QSlider(Qt::Horizontal);

      s->setRange(low, high);
      s->setValue(start);
      s->setMinimumHeight(22);
      grid->addWidget(s, 4, n);
      value->setText(QString::number(start) + "%");
      connect(s, &QSlider::valueChanged, this, [this, value](int v) {
        value->setText(QString::number(v) + "%");
        refresh();
      });
      return s;
    };
    contrast = slider(0, 40, 240, Options{}.contrast);
    brightness = slider(1, -80, 80, Options{}.brightness);
    edge = slider(2, 0, 200, Options{}.edge);
    zoom = slider(3, 100, 500, Options{}.zoom);
    auto footer = row();
    footer->addWidget(hint);
    footer->addStretch();
    shortcuts = new QLabel;
    shortcuts->setObjectName("muted");
    footer->addWidget(shortcuts);
    translate();
    connect(language, &QComboBox::currentIndexChanged, this, [this] {
      const auto code = language->currentData().toString();
      preferences().setValue("uiLanguage", code);
      t.set(code);
      translate();
    });
    connect(&watcher, &QFutureWatcher<Result>::finished, this,
            [this] { finished(); });
    resolution->updateScreen();
    resolution->changed = [this] {
      opt.offset =
          demoSource && fit->currentIndex() == 0 ? demoOffset() : QPointF{};
      refresh();
    };
    for (auto c : {cell, fit})
      connect(c, &QComboBox::currentIndexChanged, this, [this, c] {
        if (c == fit)
          opt.offset =
              demoSource && fit->currentIndex() == 0 ? demoOffset() : QPointF{};
        refresh();
      });
    connect(invert, &QPushButton::toggled, this, [this] {
      original->setChecked(false);
      refresh();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
      opt.offset =
          demoSource && fit->currentIndex() == 0 ? demoOffset() : QPointF{};
      invert->setChecked(Options{}.invert);
      cell->setCurrentIndex(cell->findData(Options{}.cell));
      palette->reset();
      lettering->reset();
      fit->setCurrentIndex(Options{}.fit);
      contrast->setValue(Options{}.contrast);
      brightness->setValue(Options{}.brightness);
      edge->setValue(Options{}.edge);
      zoom->setValue(Options{}.zoom);
      original->setChecked(false);
      actual->setChecked(false);
      refresh();
    });
    connect(original, &QPushButton::toggled, this, [this] { display(); });
    connect(actual, &QPushButton::toggled, this, [this](bool on) {
      preview->actual = on;
      preview->pan = {};
      preview->update();
    });
    preview->moveFrame = [this](QPointF delta) {
      opt.offset += delta;
      refresh();
    };
    connect(load, &QPushButton::clicked, this, [this] {
      open(QFileDialog::getOpenFileName(
          this, t("Открыть изображение", "Open image"), {},
          t("Картинки", "Images") +
              " (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tiff *.avif);;" +
              t("Все файлы", "All files") + " (*)"));
    });
    connect(clip, &QPushButton::clicked, this,
            [this] { paste(QApplication::clipboard()->mimeData()); });
    connect(copy, &QPushButton::clicked, this,
            [this] { request(Action::Copy); });
    connect(png, &QPushButton::clicked, this, [this] { request(Action::Png); });
    connect(txt, &QPushButton::clicked, this, [this] { request(Action::Txt); });
    resize(1360, 915);
    if (auto screen = QGuiApplication::primaryScreen())
      resize(size().boundedTo(screen->availableGeometry().size() * .92));
    if (!file.isEmpty())
      open(file);
    if (source.isNull())
      take(demo(), {}, true);
  }
  ~Window() { watcher.waitForFinished(); }
};
} // namespace
QWidget *createWindow(const QString &file, const QString &lang) {
  return new Window(file, lang);
}
