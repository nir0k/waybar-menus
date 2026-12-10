#include "core/settings_window.h"

#include "core/application.h"
#include "core/settings.h"
#include "core/theme.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace ui {

/// Creates the tab bar and one scrollable page per tab.
SettingsWindow::SettingsWindow(QApplication &app, QList<SettingsTab> tabs) : m_app(app), m_tabs(std::move(tabs))
{
    // The tab bar measures its tabs when they are added, so the font is set first.
    applyTheme(m_app, ui::roles(settings::load()));
    setWindowTitle(tr("Settings"));
    setMinimumSize(rem(28), rem(22));
    resize(rem(36), rem(40));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *header = new QWidget;
    auto *top = new QHBoxLayout(header);
    top->setContentsMargins(rem(), rem(0.5), rem(), 0);
    m_bar = new QTabBar(header);
    m_bar->setDrawBase(false);
    m_bar->setExpanding(false);
    m_bar->setUsesScrollButtons(false);
    m_bar->setFocusPolicy(Qt::TabFocus);
    m_bar->setAccessibleName(tr("Sections"));
    top->addWidget(m_bar);
    top->addStretch(1);
    layout->addWidget(centred(header, rem(34), this));

    m_pages = new QStackedWidget(this);
    for (const SettingsTab &tab : std::as_const(m_tabs)) {
        m_bar->addTab(tab.title());
        auto *page = new QScrollArea(m_pages);
        page->setFocusPolicy(Qt::NoFocus);
        page->setFrameShape(QFrame::NoFrame);
        page->setWidgetResizable(true);
        page->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_pages->addWidget(page);
    }
    layout->addWidget(m_pages, 1);
    connect(m_bar, &QTabBar::currentChanged, m_pages, &QStackedWidget::setCurrentIndex);
    addTabShortcuts(m_bar, this);
    build();
}

/// Switches to the tab with the id.
void SettingsWindow::open(const QByteArray &id)
{
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs[i].id == id)
            m_bar->setCurrentIndex(i);
    }
}

/// Rebuilds the forms, keeping the scroll positions and the keyboard focus.
void SettingsWindow::build()
{
    const Roles roles = ui::roles(settings::load());
    applyTheme(m_app, roles);
    QString focused;
    if (const QWidget *widget = QApplication::focusWidget(); widget && m_pages->isAncestorOf(widget))
        focused = widget->accessibleName();

    for (int i = 0; i < m_tabs.size(); ++i) {
        auto *page = static_cast<QScrollArea *>(m_pages->widget(i));
        const int position = page->verticalScrollBar()->value();
        // The old form may be the one that asked for the change, so it is deleted later.
        if (QWidget *old = page->takeWidget()) {
            old->hide();
            old->deleteLater();
        }
        auto *form = new SettingsForm(roles);
        m_tabs[i].build(*form);
        // Queued: rows add their own connections that must finish first.
        connect(form, &SettingsForm::preferencesChanged, this, &SettingsWindow::build, Qt::QueuedConnection);
        page->setWidget(centred(form, rem(34), nullptr));
        // The range is known only after layout, so the position is restored then.
        QTimer::singleShot(0, page, [page, position] { page->verticalScrollBar()->setValue(position); });
        if (!focused.isEmpty() && i == m_bar->currentIndex()) {
            for (QWidget *widget : form->findChildren<QWidget *>()) {
                if (widget->accessibleName() == focused)
                    widget->setFocus(Qt::TabFocusReason);
            }
        }
    }
}

/// Opens the window or hands the tab to the one that is open.
int runSettings(int argc, char **argv, const QByteArray &id, const QList<SettingsTab> &tabs)
{
    if (!id.isEmpty() && std::none_of(tabs.begin(), tabs.end(), [&](const SettingsTab &tab) { return tab.id == id; }))
        return 2;

    QApplication app(argc, argv);
    core::setUpApplication(app);
    // The Wayland application id, which window rules match.
    QGuiApplication::setDesktopFileName(QStringLiteral("waybar-menus-settings"));
    core::Translation translation;

    QLocalServer server;
    if (!core::claimInstance(server, QStringLiteral("waybar-menus-settings"), id + '\n')) {
        // A Wayland client cannot raise another one, so the compositor is asked to.
        QProcess::execute(QStringLiteral("swaymsg"), {QStringLiteral("-q"), QStringLiteral("[app_id=waybar-menus-settings] focus")});
        return 0;
    }
    SettingsWindow window(app, tabs);
    window.open(id);
    QObject::connect(&server, &QLocalServer::newConnection, &window, [&] {
        QLocalSocket *socket = server.nextPendingConnection();
        QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        const auto read = [socket, &window] {
            if (socket->canReadLine())
                window.open(socket->readLine().trimmed());
        };
        QObject::connect(socket, &QLocalSocket::readyRead, &window, read);
        read();
    });
    window.show();
    window.setFocus();
    return app.exec();
}

/// An open drop-down takes Escape itself, so this closes only the window.
void SettingsWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
        close();
    else
        QWidget::keyPressEvent(event);
}


}  // namespace ui
