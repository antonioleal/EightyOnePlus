/* EightyOne+ - sound output through SDL3.
 *
 * Upstream plays each emulated frame's samples through DirectSound
 * (sound/SoundDX.cpp).  Here they go into an SDL3 audio stream on the
 * default playback device; SDL converts to the device's format and rate.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "audio_sdl.h"

#include <SDL3/SDL.h>

AudioOutput::AudioOutput()
        : stream_(nullptr), rate_(0), channels_(0), fps_(50), sdlInitialised_(false)
{
}

AudioOutput::~AudioOutput()
{
        Close();
        if (sdlInitialised_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

bool AudioOutput::Open(int sampleRate, int channels, int fps)
{
        if (stream_ && sampleRate == rate_ && channels == channels_)
        {
                fps_ = fps > 0 ? fps : 50;      // frame size changes only
                return true;
        }
        Close();

        if (!sdlInitialised_)
        {
                SDL_SetHint(SDL_HINT_APP_NAME, "EightyOne+");
                // SDL would turn SIGINT/SIGTERM into an SDL quit event that
                // nobody reads here (wx owns the main loop), making the
                // emulator ignore kill/logout.  Keep the default handlers.
                SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
                if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
                {
                        error_ = SDL_GetError();
                        return false;
                }
                sdlInitialised_ = true;
        }

        SDL_AudioSpec spec;
        spec.format = SDL_AUDIO_S16;
        spec.channels = channels;
        spec.freq = sampleRate;

        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
        if (!stream_)
        {
                error_ = SDL_GetError();
                return false;
        }

        rate_ = sampleRate;
        channels_ = channels;
        fps_ = fps > 0 ? fps : 50;
        SDL_ResumeAudioStreamDevice(stream_);   // devices start paused
        return true;
}

void AudioOutput::Close()
{
        if (stream_)
        {
                SDL_DestroyAudioStream(stream_);
                stream_ = nullptr;
        }
}

void AudioOutput::Write(const int16_t* samples, int frames)
{
        if (!stream_ || frames <= 0) return;
        SDL_PutAudioStreamData(stream_, samples, frames * channels_ * (int)sizeof(int16_t));
}

double AudioOutput::QueuedFrames() const
{
        if (!stream_) return 0;
        int bytes = SDL_GetAudioStreamQueued(stream_);
        if (bytes < 0) return 0;
        double bytesPerVideoFrame = (double)rate_ / fps_ * channels_ * sizeof(int16_t);
        return bytes / bytesPerVideoFrame;
}

// Stops or restarts the device; the queued sound waits meanwhile.
void AudioOutput::Pause(bool paused)
{
        if (!stream_) return;
        if (paused) SDL_PauseAudioStreamDevice(stream_);
        else SDL_ResumeAudioStreamDevice(stream_);
}

void AudioOutput::Clear()
{
        if (stream_) SDL_ClearAudioStream(stream_);
}
