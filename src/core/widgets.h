#pragma once

#include "core/theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>

#include <functional>

class QTabBar;

namespace ui {

/// An outlined group whose small caption sits in a gap of the top border, as the label of an
/// outlined text field does. Children go into its layout.
class FieldGroup : public QWidget {
    Q_OBJECT

public:
    /// Creates the group with its caption.
    FieldGroup(const Roles &roles, const QString &caption, QWidget *parent = nullptr);

protected:
    /// Draws the outline with the gap and the caption in it; what is behind shows through.
    void paintEvent(QPaintEvent *event) override;

private:
    /// Returns the font of the caption.
    QFont captionFont() const;

    Roles m_roles;
    QString m_caption;
};

/// A drop-down that draws the chevron icon and ignores the wheel, so scrolling over
/// it never switches devices by accident.
class Dropdown : public QComboBox {
    Q_OBJECT

public:
    /// Creates a drop-down whose width does not follow its longest item.
    explicit Dropdown(const Roles &roles, QWidget *parent = nullptr);

protected:
    /// Draws the control and its chevron, eliding a long current value.
    void paintEvent(QPaintEvent *event) override;
    /// Passes the wheel to the parent.
    void wheelEvent(QWheelEvent *event) override;
    /// Opens the list for keys that would otherwise change the value of a closed one.
    void keyPressEvent(QKeyEvent *event) override;

private:
    Roles m_roles;
};

/// A check box that draws a check mark on its filled indicator: the style sheet can only fill it.
class CheckBox : public QCheckBox {
    Q_OBJECT

public:
    /// Creates a check box whose accessible name is its text.
    CheckBox(const Roles &roles, const QString &text, QWidget *parent = nullptr);

protected:
    /// Draws the styled control and, when checked, the mark.
    void paintEvent(QPaintEvent *event) override;

private:
    Roles m_roles;
};

/// A single-line label that cuts long text with an ellipsis and keeps it in the tooltip.
class ElidedLabel : public QLabel {
    Q_OBJECT

public:
    /// Creates an empty label.
    explicit ElidedLabel(QWidget *parent = nullptr);
    /// Sets the full text.
    void setFullText(const QString &text);

protected:
    /// Elides the text to the new width.
    void resizeEvent(QResizeEvent *event) override;

private:
    /// Shows as much of the full text as fits.
    void elide();

    QString m_text;
};

/// Puts a widget in the middle of a row and keeps it from growing beyond `width`.
QWidget *centred(QWidget *column, int width, QWidget *parent);
/// Calls `step` with 1 or -1 for Ctrl+Tab, Ctrl+Page Down and their reverses anywhere in `window`.
void addSectionShortcuts(QWidget *window, const std::function<void(int)> &step);
/// Lets the same keys switch the tabs from anywhere in `window`.
void addTabShortcuts(QTabBar *tabs, QWidget *window);

}  // namespace ui
