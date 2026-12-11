#include "core/popup_window.h"

#include "core/popup_page.h"
#include "core/settings.h"

#include <LayerShellQt/Window>

#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QProcess>
#include <QScreen>
#include <QVBoxLayout>
#include <QWindow>

#include <utility>

namespace popup {
namespace {

/// Name and reserved edges of the output that has the focus.
struct FocusedOutput {
    QString name;
    QMargins reserved{0, 32, 0, 0};
};

/// Asks sway for a JSON list; returns an empty one if it does not answer.
QJsonArray swayQuery(const QString &type)
{
    QProcess process;
    process.start(QStringLiteral("swaymsg"), {QStringLiteral("-t"), type, QStringLiteral("-r")});
    if (!process.waitForFinished(500))
        return {};
    return QJsonDocument::fromJson(process.readAllStandardOutput()).array();
}

/// Finds the focused output and the room its bars take, from the workspace shown on it.
FocusedOutput focusedOutput()
{
    FocusedOutput result;
    QJsonObject workspace;
    for (const auto &value : swayQuery(QStringLiteral("get_workspaces"))) {
        if (value.toObject()["focused"].toBool())
            workspace = value.toObject();
    }
    result.name = workspace["output"].toString();
    for (const auto &value : swayQuery(QStringLiteral("get_outputs"))) {
        if (value.toObject()["name"].toString() != result.name)
            continue;
        const QJsonValue output = value.toObject()["rect"];
        const QJsonValue inner = workspace["rect"];
        const int left = inner["x"].toInt() - output["x"].toInt();
        const int top = inner["y"].toInt() - output["y"].toInt();
        result.reserved = {left, top, output["width"].toInt() - inner["width"].toInt() - left,
                           output["height"].toInt() - inner["height"].toInt() - top};
    }
    return result;
}

}  // namespace

/// Creates the surface on the focused output; show() maps it.
PopupWindow::PopupWindow(QApplication &app, Content content) : m_app(app), m_content(std::move(content))
{
    setWindowTitle(m_content.title);
    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    // The window holds the focus on opening, so no button is highlighted before Tab is pressed.
    setFocusPolicy(Qt::ClickFocus);

    const FocusedOutput output = focusedOutput();
    m_reserved = output.reserved;
    QScreen *target = QGuiApplication::primaryScreen();
    for (QScreen *screen : QGuiApplication::screens()) {
        if (screen->name() == output.name)
            target = screen;
    }
    setScreen(target);
    resize(target->size());

    winId();
    auto *shell = LayerShellQt::Window::get(windowHandle());
    shell->setScope(QStringLiteral("waybar-menus"));
    shell->setLayer(LayerShellQt::Window::LayerOverlay);
    shell->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop | LayerShellQt::Window::AnchorBottom
                                                   | LayerShellQt::Window::AnchorLeft | LayerShellQt::Window::AnchorRight));
    shell->setExclusiveZone(-1);
    shell->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityExclusive);
    shell->setScreen(target);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("card"));
    auto *layout = new QVBoxLayout(m_card);
    layout->setContentsMargins(ui::rem(), ui::rem(0.8), ui::rem(), ui::rem());
    m_card->installEventFilter(this);
    build();
}

/// Applies the theme and creates the page.
void PopupWindow::build()
{
    const ui::Roles roles = ui::roles(settings::load());
    ui::applyTheme(m_app, roles);
    m_page = m_content.page(roles, m_card);
    m_card->layout()->addWidget(m_page);
    connect(m_page, &Page::settingsRequested, this, [this] {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("settings"), m_content.settingsTab});
        close();
    });
    connect(m_page, &Page::closeRequested, this, &QWidget::close);
    connect(m_page, &Page::placementChanged, this, &PopupWindow::place);
    place();
}

/// Sizes the card to its content and puts it at the configured place.
void PopupWindow::place()
{
    if (!m_page)
        return;
    constexpr int gap = 4;
    // A narrow output gets a narrower card.
    const int room = this->width() - m_reserved.left() - m_reserved.right() - 2 * gap;
    m_card->setFixedWidth(std::min(ui::rem(m_content.width), room));
    m_page->layout()->activate();
    m_card->layout()->activate();
    // With wrapped text the height follows the width; the size hint assumes a width of its own.
    const int wanted = m_card->hasHeightForWidth() ? m_card->heightForWidth(m_card->width()) : m_card->sizeHint().height();
    const int height = std::min(wanted, this->height() - m_reserved.top() - m_reserved.bottom() - 2 * gap);
    m_card->resize(m_card->width(), height);

    const auto position = settings::load().position;
    const bool bottom = position == settings::Position::BottomLeft || position == settings::Position::BottomRight;
    int x = width() - m_reserved.right() - m_card->width() - gap;
    if (position == settings::Position::TopLeft || position == settings::Position::BottomLeft)
        x = m_reserved.left() + gap;
    else if (position == settings::Position::TopCenter)
        x = (width() - m_card->width()) / 2;
    const int y = bottom ? this->height() - m_reserved.bottom() - height - gap : m_reserved.top() + gap;
    m_card->move(x, y);
}

/// Closes on a press outside the card, unless the page holds the popup open.
void PopupWindow::mousePressEvent(QMouseEvent *event)
{
    if (!m_card->geometry().contains(event->position().toPoint()) && !(m_page && m_page->holdsOutsideClick()))
        close();
}

/// Lets the page close what it has open, then closes on Escape.
void PopupWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() != Qt::Key_Escape) {
        QWidget::keyPressEvent(event);
        return;
    }
    if (!m_page || !m_page->handleEscape())
        close();
}

/// Keeps the card at its place when the surface is configured.
void PopupWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    place();
}

/// Follows content size changes of the card.
bool PopupWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_card && event->type() == QEvent::LayoutRequest)
        place();
    return QWidget::eventFilter(watched, event);
}

}  // namespace popup
