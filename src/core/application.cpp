#include "core/application.h"

#include <QCoreApplication>
#include <QLocale>

namespace core {

/// Gives the application the name of the program.
void setUpApplication(QCoreApplication &app)
{
    app.setApplicationName(QStringLiteral("waybar-menus"));
}

/// Installs the translation, if there is one.
Translation::Translation()
{
    if (m_translator.load(QLocale::system(), QStringLiteral("waybar-menus"), QStringLiteral("_"), QStringLiteral(":/i18n")))
        QCoreApplication::installTranslator(&m_translator);
}

}  // namespace core
