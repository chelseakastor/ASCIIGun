#include "window.h"
#include "render.h"
#include <QtConcurrent/QtConcurrentRun>
#include <QtWidgets>

namespace {
const char sheet[] = R"(
QWidget{background:#121416;color:#eef1f3;font-family:"Noto Sans",sans-serif;font-size:14px;}
QLabel#brand{font-size:21px;font-weight:800;}
QLabel#mark{color:#bbf669;font:bold 24px "DejaVu Sans Mono";}
QLabel#muted{color:#99a5b0;font-size:13px;}
QLabel#value{color:#bbf669;font:13px "DejaVu Sans Mono";}
QPushButton,QComboBox{background:#22262a;border:1px solid #373c42;border-radius:7px;padding:8px 13px;}
QComboBox{padding-right:26px;}
QComboBox QAbstractItemView{selection-background-color:#444b53;}
QPushButton:hover,QComboBox:hover,QPushButton:focus,QComboBox:focus{border-color:#a1ce6b;}
QPushButton:checked{background:#26361e;color:#baf873;border-color:#587a41;}
QPushButton#primary{background:#bcf568;color:#101514;font-weight:bold;}
QPushButton:disabled{color:#737a81;}
QSlider::groove:horizontal{height:5px;background:#353a40;border-radius:2px;}
QSlider::sub-page:horizontal{background:#baf36a;border-radius:2px;}
QSlider::handle:horizontal{background:#e5efdb;width:14px;border-radius:7px;margin:-5px 0;}
QFrame#rule{background:#32363b;}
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
    p.fillRect(rect(), QColor("#090b0d"));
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
    setWindowTitle("ASCII Wide");
    setAcceptDrops(true);
    setStyleSheet(sheet);
    setWindowIcon(QIcon::fromTheme("ascii-wide"));
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(24, 18, 24, 16);
    root->setSpacing(13);
    auto row = [&]() {
      auto l = new QHBoxLayout;
      l->setSpacing(10);
      root->addLayout(l);
      return l;
    };
    auto button = [](QHBoxLayout *r, QString text, QString key = {}) {
      auto b = new QPushButton(text);
      r->addWidget(b);
      if (!key.isEmpty()) {
        b->setShortcut(QKeySequence(key));
        b->setToolTip(key);
      }
      return b;
    };
    auto header = row();
    auto mark = new QLabel("///");
    mark->setObjectName("mark");
    header->addWidget(mark);
    auto name = new QLabel("ASCII Wide");
    name->setObjectName("brand");
    header->addWidget(name);
    for (auto l : {fileName, stats, hint}) {
      l->setObjectName("muted");
      l->setTextFormat(Qt::PlainText);
    }
    header->addSpacing(8);
    header->addWidget(fileName);
    header->addStretch();
    auto load = button(header, "Открыть", "Ctrl+O");
    auto clip = button(header, "Вставить", "Ctrl+V");
    header->addSpacing(10);
    copy = button(header, "Копировать", "Ctrl+C");
    txt = button(header, "↓  TXT", "Ctrl+Shift+S");
    png = button(header, "↓  PNG", "Ctrl+S");
    png->setObjectName("primary");
    root->addWidget(preview, 1);
    auto tools = row();
    original = button(tools, "Оригинал", "Space");
    actual = button(tools, "Масштаб 100%", "Ctrl+1");
    original->setCheckable(true);
    actual->setCheckable(true);
    tools->addSpacing(8);
    tools->addWidget(stats);
    tools->addStretch();
    auto reset = button(tools, "Сбросить");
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
      grid->addWidget(new QLabel(label), 0, n);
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
        {"Серебро", "Цвет оригинала", "Терминал", "Янтарь", "Бумага"});
    fit = combo(3, "Кадрирование");
    fit->addItems({"Заполнить экран", "Вместить целиком"});
    auto slider = [&](int n, QString label, int low, int high, int start) {
      auto bar = new QHBoxLayout;
      bar->addWidget(new QLabel(label));
      bar->addStretch();
      auto value = new QLabel;
      value->setObjectName("value");
      bar->addWidget(value);
      grid->addLayout(bar, 2, n);
      auto s = new QSlider(Qt::Horizontal);
      s->setRange(low, high);
      s->setValue(start);
      s->setMinimumHeight(22);
      grid->addWidget(s, 3, n);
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
    root->addWidget(hint);
    hint->setText(
        "Перетащи файл в окно или вставь из буфера. Двигай кадр мышью.");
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
    take(demo(), "Демо   /   Сатурн");
    if (!file.isEmpty())
      open(file);
  }
  ~Window() { watcher.waitForFinished(); }
};
} // namespace
QWidget *createWindow(const QString &file) { return new Window(file); }
