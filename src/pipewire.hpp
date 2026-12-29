#ifndef PIPEWIRE_HPP
#define PIPEWIRE_HPP

#include "audio.hpp"

#include <pipewire/pipewire.h>
#include <spa/utils/ringbuffer.h>

class PipeWireReader : public AudioReader
{
public:
    ~PipeWireReader();
    bool init() override;
    void start() override;
    uint64_t get_time_base() const override;

    struct pw_thread_loop *thread_loop = nullptr;
    struct pw_context *context = nullptr;
    struct pw_core *core = nullptr;
    struct spa_hook core_listener;
    struct pw_stream *stream = nullptr;
    struct spa_hook stream_listener;

    int seq = 0;
    bool source_found = false;
    bool source_is_sink = false;

    struct spa_ringbuffer ring;
    uint8_t *ring_data = nullptr;
    struct spa_source *audio_ready = nullptr;
    int64_t bytes_received = 0;

    uint8_t *buf = nullptr;

    uint64_t time_base = 0;
};

#endif /* end of include guard: PIPEWIRE_HPP */
