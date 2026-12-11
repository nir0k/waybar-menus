#include "core/settings_window.h"

#include "core/application.h"
#include "core/icons.h"
#include "core/popup_window.h"
#include "core/settings.h"
#include "core/theme.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QLocalServer>
#include <QLocalSocket>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace ui {

/// Creates the header, the section list and one scrollable page per section.
SettingsPage::SettingsPage(QApplication &app, QList<SettingsTab> tabs, QWidget *parent)
    : popup::Page(parent), m_app(app), m_tabs(std::move(tabs))
{
    m_tabs.removeIf([](const SettingsTab &tab) { return tab.hidden; });

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(rem(0.6));

    auto *header = new QHBoxLayout;
    m_title = new QLabel(this);
    m_title->setProperty("textRole", "section");
    m_close = new QToolButton(this);
    m_close->setFocusPolicy(Qt::TabFocus);
    header->addWidget(m_title, 1);
    header->addWidget(m_close);
    outer->addLayout(header);
    connect(m_close, &QToolButton::clicked, this, &popup::Page::closeRequested);

    auto *body = new QHBoxLayout;
    body->setSpacing(0);
    outer->addLayout(body, 1);

    m_sections = new QListWidget(this);
    m_sections->setObjectName(QStringLiteral("sections"));
    m_sections->setFixedWidth(rem(10.5));
    m_sections->setIconSize({rem(1.15), rem(1.15)});
    m_sections->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    body->addWidget(m_sections);

    m_pages = new QStackedWidget(this);
    for (int i = 0; i < m_tabs.size(); ++i) {
        auto *item = new QListWidgetItem(m_sections);
        item->setSizeHint({0, rem(2.4)});
        // Scrolls sideways only on an output too narrow for the forms.
        auto *page = new QScrollArea(m_pages);
        page->setFocusPolicy(Qt::NoFocus);
        page->setFrameShape(QFrame::NoFrame);
        page->setWidgetResizable(true);
        m_pages->addWidget(page);
    }
    body->addWidget(m_pages, 1);
    // Connected before the pages switch: Qt would move the focus of the hidden page to a control of
    // the new one, which the next key press would change unnoticed.
    connect(m_sections, &QListWidget::currentRowChanged, this, [this] {
        if (const QWidget *widget = QApplication::focusWidget(); widget && m_pages->isAncestorOf(widget))
            m_sections->setFocus(Qt::TabFocusReason);
    });
    connect(m_sections, &QListWidget::currentRowChanged, m_pages, &QStackedWidget::setCurrentIndex);
    m_sections->setCurrentRow(0);
    addSectionShortcuts(this, [this](int by) {
        const int count = m_sections->count();
        m_sections->setCurrentRow((m_sections->currentRow() + by + count) % count);
    });
    build();
}

/// Is cut to the height of the output by the popup.
QSize SettingsPage::sizeHint() const
{
    return {rem(44), rem(38)};
}

/// Switches to the section with the id.
void SettingsPage::open(const QByteArray &id)
{
    for (int i = 0; i < m_tabs.size(); ++i) {
        if (m_tabs[i].id != id)
            continue;
        // A list left open belongs to the section being left.
        if (QWidget *popup = QApplication::activePopupWidget())
            popup->close();
        m_sections->setCurrentRow(i);
    }
}

/// Rebuilds the forms, keeping the scroll positions and the keyboard focus.
void SettingsPage::build()
{
    core::applyLanguage();
    const Roles roles = ui::roles(settings::load());
    applyTheme(m_app, roles);

    // A control is found again by its name, or by its place when the language renamed it.
    QString focusedName;
    qsizetype focusedPlace = -1;
    if (QWidget *widget = QApplication::focusWidget(); widget && m_pages->isAncestorOf(widget)) {
        focusedName = widget->accessibleName();
        const auto *page = static_cast<QScrollArea *>(m_pages->currentWidget());
        focusedPlace = page->widget()->findChildren<QWidget *>().indexOf(widget);
    }

    m_title->setText(tr("Settings"));
    window()->setWindowTitle(m_title->text());
    m_close->setIcon(glyphIcon(QStringLiteral("Close"), roles.onSurfaceVariant, rem(1.25)));
    m_close->setToolTip(tr("Close"));
    m_close->setAccessibleName(tr("Close"));
    m_sections->setAccessibleName(tr("Sections"));

    for (int i = 0; i < m_tabs.size(); ++i) {
        QListWidgetItem *item = m_sections->item(i);
        item->setText(m_tabs[i].title());
        // The selected row would otherwise tint the glyph with the highlight colour.
        QIcon icon = glyphIcon(m_tabs[i].icon, roles.onSurfaceVariant, rem(1.15));
        icon.addPixmap(glyphIcon(m_tabs[i].icon, roles.onSurface, rem(1.15)).pixmap(QSize(rem(1.15), rem(1.15)), 2.0),
                       QIcon::Selected);
        item->setIcon(icon);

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
        connect(form, &SettingsForm::preferencesChanged, this, &SettingsPage::build, Qt::QueuedConnection);
        form->setMaximumWidth(rem(34));
        page->setWidget(form);
        // The range is known only after layout, so the position is restored then.
        QTimer::singleShot(0, page, [page, position] { page->verticalScrollBar()->setValue(position); });
        if (focusedPlace >= 0 && i == m_sections->currentRow()) {
            const QList<QWidget *> widgets = page->widget()->findChildren<QWidget *>();
            QWidget *target = nullptr;
            for (QWidget *widget : widgets) {
                if (!focusedName.isEmpty() && widget->accessibleName() == focusedName)
                    target = widget;
            }
            if (!target)
                target = widgets.value(focusedPlace);
            if (target)
                target->setFocus(Qt::TabFocusReason);
        }
    }
    emit placementChanged();
}

/// Opens the card or hands the section to the one that is open.
int runSettings(int argc, char **argv, const QByteArray &id, const QList<SettingsTab> &tabs)
{
    if (!id.isEmpty() && std::none_of(tabs.begin(), tabs.end(), [&](const SettingsTab &tab) { return tab.id == id; }))
        return 2;

    QApplication app(argc, argv);
    core::setUpApplication(app);
    core::applyLanguage();

    QLocalServer server;
    if (!core::claimInstance(server, QStringLiteral("waybar-menus-settings"), id + '\n'))
        return 0;

    SettingsPage *page = nullptr;
    popup::PopupWindow window(app, {QCoreApplication::translate("ui::SettingsPage", "Settings"),
                                    [&](const Roles &, QWidget *parent) -> popup::Page * {
                                        page = new SettingsPage(app, tabs, parent);
                                        return page;
                                    },
                                    QString(), 46});
    page->open(id);
    QObject::connect(&server, &QLocalServer::newConnection, page, [&] {
        QLocalSocket *socket = server.nextPendingConnection();
        QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        const auto read = [socket, &page] {
            if (socket->canReadLine())
                page->open(socket->readLine().trimmed());
        };
        QObject::connect(socket, &QLocalSocket::readyRead, page, read);
        read();
    });
    window.show();
    window.setFocus();
    return app.exec();
}

}  // namespace ui
