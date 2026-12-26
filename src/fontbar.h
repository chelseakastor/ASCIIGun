#pragma once
#include "language.h"
#include "render.h"
#include <QtWidgets>
#include <functional>

class FontBar : public QWidget {
  const Language &t;
  QComboBox *family = new QComboBox;
  QPushButton *bold = new QPushButton("B");
  QPushButton *add = new QPushButton;
  QPushButton *dots = new QPushButton;
  QList<Lettering> fonts;
  void append(QString label, const Lettering &type, const QString &tip) {
    fonts.append(type);
    family->addItem(label);
    family->setItemData(family->count() - 1, tip, Qt::ToolTipRole);
  }
  void updateUi() {
    family->setEnabled(!dots->isChecked());
    family->setToolTip(dots->isChecked()
                           ? dots->toolTip()
                           : family->currentData(Qt::ToolTipRole).toString());
    bold->setToolTip(dots->isChecked() ? t("Крупные точки", "Larger dots")
                                       : t("Жирный шрифт", "Bold"));
    bold->setAccessibleName(bold->toolTip());
  }
  void notify() {
    updateUi();
    if (changed)
      changed();
  }

public:
  std::function<void()> changed;
  Lettering selected() const {
    Lettering type = fonts.at(family->currentIndex());
    type.bold = bold->isChecked();
    type.braille = dots->isChecked();
    return type;
  }
  void reset() {
    QSignalBlocker first(family), second(bold), third(dots);
    family->setCurrentIndex(0);
    bold->setChecked(true);
    dots->setChecked(false);
    updateUi();
  }
  void translate() {
    family->setAccessibleName(t("Шрифт ASCII", "ASCII font"));
    dots->setText(t(" Брайль", " Braille"));
    dots->setAccessibleName(dots->text().trimmed());
    dots->setToolTip(t("Узор из точек 2 × 4 · текст Unicode",
                       "2 × 4 dot patterns · Unicode text"));
    add->setToolTip(t("Загрузить шрифт (TTF, OTF)", "Load font (TTF, OTF)"));
    add->setAccessibleName(add->toolTip());
    updateUi();
  }
  bool importFile(const QString &path) {
    Lettering type;
    if (!loadTypeface(path, type))
      return false;
    QSignalBlocker a(family), b(dots);
    int index = 0;
    while (index < fonts.size() && fonts.at(index).fileData != type.fileData)
      ++index;
    if (index == fonts.size())
      append(QFileInfo(path).fileName(), type, path);
    family->setCurrentIndex(index);
    dots->setChecked(false);
    notify();
    return true;
  }
  explicit FontBar(const Language &lang) : t(lang) {
    auto line = new QHBoxLayout(this);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(6);
    family->setObjectName("typeface");
    family->setFixedWidth(205);
    family->setView(new QListView);
    family->view()->setMinimumWidth(310);
    family->setMaxVisibleItems(12);
    Lettering type;
    append(type.family, type, type.family);
    type.pixel = true;
    append("Pixel", type, "DejaVu Sans Mono · 1 bit");
    type.pixel = false;
    for (const auto &name : QFontDatabase::families()) {
      if (name == Lettering{}.family || !QFontDatabase::isFixedPitch(name) ||
          !QFontDatabase::writingSystems(name).contains(QFontDatabase::Latin))
        continue;
      type.family = name;
      append(name, type, name);
    }
    line->addWidget(family);
    add->setObjectName("addFont");
    add->setIcon(QIcon(":/font-add.svg"));
    bold->setObjectName("bold");
    dots->setObjectName("braille");
    dots->setIcon(QIcon(":/braille.svg"));
    bold->setCheckable(true);
    dots->setCheckable(true);
    for (auto button : {add, bold, dots}) {
      button->setIconSize(QSize(18, 18));
      button->setCursor(Qt::PointingHandCursor);
      button->setFixedHeight(34);
      if (button != dots)
        button->setFixedWidth(34);
      line->addWidget(button);
    }
    reset();
    translate();
    connect(family, &QComboBox::currentIndexChanged, this,
            [this] { notify(); });
    for (auto button : {bold, dots})
      connect(button, &QPushButton::toggled, this, [this] { notify(); });
    connect(add, &QPushButton::clicked, this, [this] {
      const auto path =
          QFileDialog::getOpenFileName(window(), add->accessibleName(), {},
                                       t("Шрифты (*.ttf *.otf *.TTF *.OTF)",
                                         "Fonts (*.ttf *.otf *.TTF *.OTF)"));
      if (!path.isEmpty() && !importFile(path))
        QMessageBox::warning(
            window(), add->accessibleName(),
            t("Не удалось открыть шрифт. Выбери TTF или OTF с символами ASCII.",
              "Could not read the font. Choose a TTF or OTF with ASCII "
              "characters."));
    });
  }
};
