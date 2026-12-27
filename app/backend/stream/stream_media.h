#pragma once

#include "ihslib.h"

typedef struct stream_media_session_t stream_media_session_t;
typedef struct stream_manager_t stream_manager_t;

stream_media_session_t *stream_media_create(stream_manager_t *manager);

void stream_media_destroy(stream_media_session_t *media);

void stream_media_set_viewport_size(stream_media_session_t *media_session, int width, int height);

void stream_media_set_overlay_height(stream_media_session_t *media_session, int height);

void stream_media_set_overlay_shown(stream_media_session_t *media_session, bool overlay);

/**
 * Get the current video format, and the delay the TV's decoder reports.
 * @param latency_us -1 if the decoder doesn't report it
 */
void stream_media_get_video_info(stream_media_session_t *media_session, int *width, int *height, bool *hevc,
                                 int *latency_us);

bool stream_media_supports_hevc(stream_media_session_t *media_session);

const IHS_StreamAudioCallbacks *stream_media_audio_callbacks();

const IHS_StreamVideoCallbacks *stream_media_video_callbacks();