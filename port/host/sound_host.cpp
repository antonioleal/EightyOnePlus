/* EightyOne+ - CDSnd (DirectSound replacement, described in
 * port/facade/sound/SoundDX.h) and CMidi stubs.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "sound/SoundDX.h"
#include "sound/midi.h"
#include "host.h"

CDSnd::CDSnd() : m_BitsPerSample(0), m_SampleRate(0), m_Channels(0), m_FPS(0), m_Open(false)
{
}

int CDSnd::Initialise(HWND, int FPS, int BitsPerSample, int SampleRate, int Channels)
{
        if (BitsPerSample != 16) return -1;     // CSound always renders 16-bit
        m_FPS = FPS;
        m_BitsPerSample = BitsPerSample;
        m_SampleRate = SampleRate;
        m_Channels = Channels;
        m_Open = GetHost()->AudioOpen(SampleRate, Channels, FPS);
        return m_Open ? 0 : -1;
}

int CDSnd::Play()
{
        return 0;
}

int CDSnd::End()
{
        if (m_Open) GetHost()->AudioClose();
        m_Open = false;
        return 0;
}

void CDSnd::Frame(unsigned char *data, unsigned int len)
{
        if (!m_Open || !m_Channels) return;
        int frames = (int)(len / (2u * m_Channels));
        GetHost()->AudioFrame((const int16_t*)data, frames, m_Channels);
}

/* MIDI output (the Spectrum 128's AY register 14 bit-banged as a serial
 * MIDI port).  Not implemented on any system (README, "Status"): every
 * call does nothing, and the sound form lists no MIDI device (only
 * upstream's "Nothing" and "Midi Mapper": midiOutGetNumDevs returns 0). */
CMidi Midi;

CMidi::CMidi() : Device(-1), MidiSerialCount(0), MidiByte(0), MidiBufferLen(0), outHandle(0) {}
void CMidi::WriteBit(int) {}
void CMidi::ClockTick(int) {}
void CMidi::Write(int) {}
void CMidi::Start(void) {}
void CMidi::Stop(void) {}
