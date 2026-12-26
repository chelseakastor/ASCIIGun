#include "window.h"
#include "render.h"
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>

namespace {
const char sheet[] = R"(
QWidget#studio { background-color:#14171d; }
QWidget#studio QWidget {font-family:"Noto Sans",sans-serif;font-size:14px;color:#e3e8f0;}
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
  QImage source;
  QString path;
  Result result;
  QFutureWatcher<Result> watcher;
  bool busy = false, dirty = false;
  Options opt;
  Preview *preview = new Preview;
  QLabel *fileName = new QLabel, *stats = new QLabel, *hint = new QLabel;
  QPushButton *original, *actual, *png, *txt, *copy;
  QComboBox *resolution, *cell, *palette, *fit;
  QSlider *contrast, *brightness, *edge, *zoom;

  void display() {
    preview->image = original->isChecked() ? result.original : result.png;
    preview->update();
  }
  void refresh() {
    opt.size = resolution->currentData().toSize();
    opt.cell = cell->currentData().toInt();
    opt.palette = palette->currentIndex();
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
    for (auto b : {png, txt, copy})
      b->setEnabled(false);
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
    for (auto b : {png, txt, copy})
      b->setEnabled(true);
    int w = opt.size.width(), h = opt.size.height();
    stats->setText(QString("%1 × %2 px    /    %3 × %4 знаков")
                       .arg(w)
                       .arg(h)
                       .arg(w / opt.cell)
                       .arg(h / (2 * opt.cell)));
  }
  void take(QImage img, const QString &label, const QString &file = {}) {
    if (img.isNull())
      return;
    img.setDevicePixelRatio(1);
    source = img;
    path = file;
    fileName->setText(fontMetrics().elidedText(label, Qt::ElideMiddle, 200));
    fileName->setToolTip(label);
    opt.offset = {};
    preview->pan = {};
    zoom->setValue(100);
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
      QMessageBox::warning(this, "Ошибка чтения", err);
      return;
    }
    take(img, QFileInfo(file).fileName(), file);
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
        take(img, "Буфер обмена");
        return;
      }
    }
    hint->setText("В буфере нет изображения");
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
    QString base = path.isEmpty()
                       ? "ascii"
                       : QFileInfo(path).completeBaseName() + "-ascii";
    QString suggested = QString("%1-%2x%3.%4")
                            .arg(base)
                            .arg(result.png.width())
                            .arg(result.png.height())
                            .arg(ext);
    QFileDialog dialog(this, "Сохранить результат", suggested,
                       isPng ? "PNG (*.png)" : "ASCII (*.txt)");
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(ext);
    if (!dialog.exec())
      return;
    auto dest = dialog.selectedFiles().value(0);
    if (dest.isEmpty())
      return;
    if (!path.isEmpty() && QFileInfo(dest) == QFileInfo(path)) {
      QMessageBox::warning(this, "Экспорт",
                           "Выбери другое имя, чтобы сохранить оригинал.");
      return;
    }
    QString err;
    if (!writeOutput(result, dest, isPng, err))
      QMessageBox::warning(this, "Ошибка записи", err);
    else
      hint->setText("Сохранено   ·   " +
                    fontMetrics().elidedText(QFileInfo(dest).fileName(),
                                             Qt::ElideMiddle, 300));
  }

public:
  Window(const QString &file) {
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
    auto load = button(header, "Открыть", "load", "Ctrl+O");
    auto clip = button(header, "Вставить", "paste", "Ctrl+V");
    separator(header);
    copy = button(header, "Копировать", "copy", "Ctrl+C");
    txt = button(header, "TXT", "save", "Ctrl+Shift+S");
    png = button(header, "PNG", "export", "Ctrl+S");
    png->setObjectName("primary");
    root->addWidget(preview, 1);
    auto tools = row();
    original = button(tools, "Оригинал", "compare", "Space");
    actual = button(tools, "100%", "zoom", "Ctrl+1");
    original->setCheckable(true);
    actual->setCheckable(true);
    stats->setObjectName("stats");
    separator(tools);
    tools->addWidget(stats);
    tools->addStretch();
    auto reset = button(tools, "Сбросить", "reset");
    for (auto b : {original, actual, reset})
      b->setObjectName("tool");
    auto rule = new QFrame;
    rule->setObjectName("rule");
    rule->setFixedHeight(1);
    root->addWidget(rule);
    auto grid = new QGridLayout;
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(9);
    root->addLayout(grid);
    auto combo = [&](int n, QString label) {
      auto c = new QComboBox;
      auto title = new QLabel(label);
      title->setObjectName("caption");
      c->setAccessibleName(label);
      c->setView(new QListView);
      grid->addWidget(title, 0, n);
      grid->addWidget(c, 1, n);
      grid->setColumnStretch(n, 1);
      return c;
    };
    resolution = combo(0, "Разрешение PNG");
    for (auto sz : {QSize(2560, 1080), QSize(3440, 1440), QSize(3840, 1600),
                    QSize(5120, 2160), QSize(1920, 1080), QSize(2560, 1440),
                    QSize(3840, 2160), QSize(1080, 1920), QSize(1080, 1080)})
      resolution->addItem(QString("%1 × %2").arg(sz.width()).arg(sz.height()),
                          sz);
    cell = combo(1, "Размер символа");
    cell->addItem("4 × 8   ·   Максимум", 4);
    cell->addItem("5 × 10   ·   Детально", 5);
    cell->addItem("6 × 12   ·   Средне", 6);
    cell->addItem("8 × 16   ·   Крупно", 8);
    cell->addItem("10 × 20   ·   Плакат", 10);
    cell->setCurrentIndex(1);
    palette = combo(2, "Палитра PNG");
    palette->addItems(
        {"Серебро", "Цвет оригинала", "Терминал", "Янтарь", "Бумага", "Лёд"});
    fit = combo(3, "Кадрирование");
    fit->addItems({"Заполнить экран", "Вместить целиком"});
    auto slider = [&](int n, QString label, int low, int high, int start) {
      auto bar = new QHBoxLayout;
      auto title = new QLabel(label);
      title->setObjectName("caption");
      bar->addWidget(title);
      bar->addStretch();
      auto value = new QLabel;
      value->setObjectName("value");
      bar->addWidget(value);
      grid->setRowMinimumHeight(2, 5);
      grid->addLayout(bar, 3, n);
      auto s = new QSlider(Qt::Horizontal);
      s->setAccessibleName(label);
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
    contrast = slider(0, "Контраст", 40, 240, 112);
    brightness = slider(1, "Яркость", -80, 80, 0);
    edge = slider(2, "Усиление контуров", 0, 200, 45);
    zoom = slider(3, "Увеличение", 100, 500, 100);
    auto footer = row();
    footer->addWidget(hint);
    footer->addStretch();
    auto shortcuts = new QLabel(
        "Ctrl+O   Открыть     ·     Ctrl+S   PNG     ·     Пробел   Сравнить");
    shortcuts->setObjectName("muted");
    footer->addWidget(shortcuts);
    hint->setText("Перетащи фото в окно или вставь из буфера.");
    connect(&watcher, &QFutureWatcher<Result>::finished, this,
            [this] { finished(); });
    for (auto c : {resolution, cell, palette, fit})
      connect(c, &QComboBox::currentIndexChanged, this, [this, c] {
        if (c == resolution || c == fit)
          opt.offset = {};
        refresh();
      });
    connect(reset, &QPushButton::clicked, this, [this] {
      opt.offset = {};
      cell->setCurrentIndex(1);
      palette->setCurrentIndex(0);
      fit->setCurrentIndex(0);
      contrast->setValue(112);
      brightness->setValue(0);
      edge->setValue(45);
      zoom->setValue(100);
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
          this, "Открыть изображение", {},
          "Картинки (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tiff *.avif);;Все "
          "файлы (*)"));
    });
    connect(clip, &QPushButton::clicked, this,
            [this] { paste(QApplication::clipboard()->mimeData()); });
    connect(copy, &QPushButton::clicked, this, [this] {
      QApplication::clipboard()->setText(QString::fromLatin1(result.text));
      hint->setText("Текст ASCII скопирован");
    });
    connect(png, &QPushButton::clicked, this, [this] { save(true); });
    connect(txt, &QPushButton::clicked, this, [this] { save(false); });
    resize(1360, 915);
    if (auto screen = QGuiApplication::primaryScreen())
      resize(size().boundedTo(screen->availableGeometry().size() * .92));
    take(demo(), "Сатурн   ·   Демо");
    if (!file.isEmpty())
      open(file);
  }
  ~Window() { watcher.waitForFinished(); }
};
} // namespace
QWidget *createWindow(const QString &file) { return new Window(file); }
