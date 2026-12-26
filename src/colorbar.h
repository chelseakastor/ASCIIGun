#pragma once
#include "language.h"
#include "render.h"
#include <QtWidgets>
#include <algorithm>
#include <functional>

// This toolbar owns the palette. The render worker only receives a copy.
class ColorBar : public QWidget {
  const Language &t;
  Colors state;
  QList<Colors> history;
  QComboBox *mode = new QComboBox;
  QComboBox *count = new QComboBox;
  QPushButton *solid = new QPushButton;
  QWidget *row = new QWidget(this);
  QLabel *label = new QLabel;
  QPushButton *shuffle = new QPushButton;
  std::array<QPushButton *, 6> chips{};
  static QIcon iconFor(ColorMode kind) {
    QPixmap icon(40, 40);
    icon.fill(Qt::transparent);
    QPainter painter(&icon);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    if (kind == ColorMode::Source) {
      QConicalGradient g(20, 20, 90);
      g.setColorAt(0, QColor("#ffc96d"));
      g.setColorAt(.25, QColor("#ff5998"));
      g.setColorAt(.5, QColor("#a57aff"));
      g.setColorAt(.75, QColor("#60eaff"));
      g.setColorAt(1, QColor("#ffc96d"));
      painter.setBrush(g);
    } else if (kind == ColorMode::Mono) {
      QLinearGradient g(0, 0, 40, 0);
      g.setColorAt(.499, Qt::white);
      g.setColorAt(.5, QColor("#090d14"));
      painter.setPen(QPen(QColor("#c1cbd9"), 2));
      painter.setBrush(g);
    } else if (kind == ColorMode::Solid)
      painter.setBrush(QColor("#a7cfff"));
    else {
      QLinearGradient g(1, 1, 39, 39);
      g.setColorAt(.12, QColor("#55ebff"));
      g.setColorAt(.5, QColor("#bb86ff"));
      g.setColorAt(.9, QColor("#ff9972"));
      painter.setBrush(g);
    }
    painter.drawEllipse(QRectF(2, 2, 36, 36));
    return QIcon(icon);
  }
  QRgb &color(int i) { return i < 0 ? state.solid : state.stops[i]; }
  void drawChips() {
    const bool grad = state.mode == ColorMode::Gradient;
    row->setVisible(grad);
    solid->setVisible(state.mode == ColorMode::Solid);
    for (int i = -1; i < 6; ++i) {
      auto chip = i < 0 ? solid : chips[i];
      if (i >= 0)
        chip->setVisible(i < state.count);
      if (i >= state.count)
        continue;
      auto value = QColor::fromRgb(color(i));
      auto hex = value.name().toUpper();
      auto name = i < 0 ? t("Цвет символов", "Character color")
                        : t("Цвет %1", "Color %1").arg(i + 1);
      if (i >= 0)
        chip->setText(" " + hex);
      chip->setToolTip(name + "   " + hex);
      chip->setAccessibleName(name);
      chip->setProperty("hex", hex);
      QPixmap pix(48, 48);
      pix.fill(Qt::transparent);
      QPainter p(&pix);
      p.setRenderHint(QPainter::Antialiasing);
      p.setPen(QPen(QColor(255, 255, 255, 55), 2));
      p.setBrush(value);
      p.drawRoundedRect(QRectF(1, 1, 46, 46), 9, 9);
      p.end();
      chip->setIcon(QIcon(pix));
    }
  }
  void notify() {
    drawChips();
    if (changed)
      changed();
  }
  void pick(int i) {
    const QRgb saved = color(i);
    // Keep the system dialog independent of the editor's dark style sheet.
    QColorDialog dialog(QColor::fromRgb(saved));
    dialog.setWindowTitle((i < 0 ? solid : chips[i])->accessibleName());
    dialog.setOption(QColorDialog::DontUseNativeDialog);
    dialog.setWindowModality(Qt::ApplicationModal);
    dialog.winId();
    if (dialog.windowHandle())
      dialog.windowHandle()->setTransientParent(window()->windowHandle());
    connect(&dialog, &QColorDialog::currentColorChanged, this,
            [this, i](const QColor &c) {
              if (c.isValid() && c.rgb() != color(i)) {
                color(i) = c.rgb();
                notify();
              }
            });
    const auto selected = dialog.exec() == QDialog::Accepted
                              ? dialog.selectedColor().rgb()
                              : saved;
    if (i >= 0 && selected != saved)
      history.clear();
    if (color(i) != selected) {
      color(i) = selected;
      notify();
    }
  }
  void mix() {
    auto &rng = *QRandomGenerator::global();
    if (history.size() >= 32)
      history.removeFirst();
    history.append(state);
    const auto before = state.stops;
    auto first = state.stops.begin(), last = first + state.count;
    std::shuffle(first, last, rng);
    if (state.stops == before)
      std::rotate(first, first + 1, last);
    // Sample once per click. Subsequent renders and exports reuse the same
    // field.
    auto &g = state.gradient;
    g.shape = Gradient::Shape((int(g.shape) + rng.bounded(1, 4)) % 4);
    g.angle = 6.283185307179586 * rng.generateDouble();
    g.center = {.24 + .52 * rng.generateDouble(),
                .24 + .52 * rng.generateDouble()};
    g.bias = .68 + .79 * rng.generateDouble();
    g.twist = (rng.bounded(2) ? 1 : -1) * (5.0 + 6.0 * rng.generateDouble());
    notify();
  }

public:
  std::function<void()> changed;
  QWidget *gradientRow() const { return row; }
  Colors colors() const { return state; }
  void reset() {
    QSignalBlocker blockMode(mode), blockCount(count);
    history.clear();
    state = Colors{};
    mode->setCurrentIndex(int(state.mode));
    count->setCurrentIndex(state.count - 2);
    drawChips();
  }
  void translate() {
    const QSignalBlocker guard(mode);
    const QStringList labels{
        t("Цветная", "Color"), t("Чёрно-белая", "Black & white"),
        t("Сплошной цвет", "Solid color"), t("Градиент", "Gradient")};
    for (int i = 0; i < 4; i++)
      mode->setItemText(i, labels.at(i));
    mode->setAccessibleName(t("Палитра PNG", "PNG palette"));
    label->setText(t("Цветов", "Colors"));
    count->setAccessibleName(t("Количество цветов", "Color count"));
    shuffle->setAccessibleName(t("Перемешать цвета", "Shuffle colors"));
    shuffle->setToolTip(t("Перемешать цвета и изменить форму градиента\nCtrl+Z "
                          "— вернуть предыдущий вариант",
                          "Shuffle colors and change gradient shape\nCtrl+Z to "
                          "restore the previous gradient"));
    for (auto button : QList<QWidget *>{mode, count})
      button->setToolTip(button->accessibleName());
    drawChips();
  }
  explicit ColorBar(const Language &lang) : t(lang) {
    auto line = new QHBoxLayout(this);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(6);
    mode->setObjectName("colorMode");
    mode->setView(new QListView);
    mode->setIconSize(QSize(16, 16));
    mode->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    for (int i = 0; i < 4; i++)
      mode->addItem(iconFor(ColorMode(i)), "");
    line->addWidget(mode, 1);
    solid->setObjectName("solidInk");
    solid->setProperty("chip", true);
    solid->setFixedSize(40, 40);
    solid->setIconSize(QSize(26, 26));
    solid->setCursor(Qt::PointingHandCursor);
    line->addWidget(solid);
    connect(solid, &QPushButton::clicked, this, [this] { pick(-1); });

    auto stops = new QHBoxLayout(row);
    stops->setContentsMargins(0, 3, 0, 2);
    stops->setSpacing(10);
    label->setObjectName("caption");
    label->setBuddy(count);
    stops->addWidget(label);
    count->setObjectName("colorCount");
    count->setView(new QListView);
    for (int i = 2; i <= 6; ++i)
      count->addItem(QString::number(i), i);
    count->setMinimumWidth(84);
    count->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    stops->addWidget(count);
    for (int i = 0; i < 6; i++) {
      auto chip = chips[i] = new QPushButton;
      chip->setObjectName("ink" + QString::number(i));
      chip->setProperty("chip", true);
      chip->setFixedHeight(36);
      chip->setIconSize(QSize(24, 24));
      chip->setCursor(Qt::PointingHandCursor);
      stops->addWidget(chip, 1);
      connect(chip, &QPushButton::clicked, this, [this, i] { pick(i); });
    }
    shuffle->setObjectName("shuffle");
    shuffle->setProperty("chip", true);
    shuffle->setFixedSize(36, 36);
    shuffle->setIcon(QIcon(":/shuffle.svg"));
    shuffle->setIconSize(QSize(18, 18));
    shuffle->setCursor(Qt::PointingHandCursor);
    stops->addWidget(shuffle);
    reset();
    translate();
    connect(mode, &QComboBox::currentIndexChanged, this, [this](int index) {
      state.mode = ColorMode(index);
      notify();
    });
    connect(count, &QComboBox::currentIndexChanged, this, [this](int) {
      history.clear();
      state.count = count->currentData().toInt();
      notify();
    });
    connect(shuffle, &QPushButton::clicked, this, [this] { mix(); });
    auto undo = new QShortcut(QKeySequence("Ctrl+Z"), shuffle);
    undo->setObjectName("undoShuffle");
    connect(undo, &QShortcut::activated, this, [this] {
      if (state.mode != ColorMode::Gradient || history.isEmpty())
        return;
      const auto previous = history.takeLast();
      state.stops = previous.stops;
      state.gradient = previous.gradient;
      notify();
    });
  }
};
