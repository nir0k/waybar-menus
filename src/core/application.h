#pragma once

#include <QTranslator>

class QCoreApplication;

namespace core {

/// Gives the application the name of the program.
void setUpApplication(QCoreApplication &app);

/// The translation of the system language for as long as the object lives; English is built in.
class Translation {
public:
    /// Installs the translation, if there is one.
    Translation();

private:
    QTranslator m_translator;
};

}  // namespace core
