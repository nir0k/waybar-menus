#pragma once

#include <QString>

namespace desktop {

/// A short notification with a progress bar.
struct Notification {
    /// Notifications with the same tag replace each other.
    QString tag;
    QString iconPath;
    QString summary;
    QString body;
    /// Progress bar position in percent.
    int value = 0;
    int timeoutMs = 1500;
};

/// Calls Notify of the freedesktop notification service. Returns false if no service could
/// take it; a service that is slow to answer counts as taken.
bool notify(const Notification &notification);

}  // namespace desktop
