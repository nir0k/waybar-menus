#include "modules/audio/feedback.h"

#include <canberra.h>

namespace audio {

/// Plays the event through libcanberra on one connection kept for the life of the process.
void playVolumeFeedback(const QString &sink)
{
    constexpr uint32_t id = 1;
    static ca_context *context = [] {
        ca_context *created = nullptr;
        if (ca_context_create(&created) != CA_SUCCESS)
            return static_cast<ca_context *>(nullptr);
        ca_context_change_props(created, CA_PROP_APPLICATION_NAME, "waybar-menus", CA_PROP_APPLICATION_ID,
                                "waybar-menus", nullptr);
        return created;
    }();
    if (!context)
        return;
    ca_context_cancel(context, id);
    ca_context_change_device(context, sink.toUtf8().constData());
    ca_context_play(context, id, CA_PROP_EVENT_ID, "audio-volume-change", CA_PROP_EVENT_DESCRIPTION,
                    "Volume changed", CA_PROP_CANBERRA_CACHE_CONTROL, "permanent", nullptr);
}

}  // namespace audio
