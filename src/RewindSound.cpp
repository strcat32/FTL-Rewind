#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

// FTL's sound across a keyframe's restore (Memory::GoTo: a seek, a look undone, RETURN, the prepared pass's end). A
// restore rolls back the game's memory, SoundControl's records of BASS's channels with it, but not BASS: what plays
// plays on. Two of those records would then stay wrong:
// - The loops (sounds.xml's fire, airLeak, repair, extinguish, nebula, healing, brawling, distress). Each plays on one
//   channel, which SoundControl::UpdateSoundLoop starts when the game's count for it rises above 0, sets the volume of
//   every tick, and fades out (BASS then stops it) when the count drops to 0. A channel the keyframe holds may have
//   stopped since: FTL would never start that loop again while its count stays up, so a fire burned silently until it
//   went out and another began. A channel started since is one the keyframe doesn't hold: FTL would never stop it.
// - The music. SoundControl's playlist, track, fight flag, fading track and the delay to the next track go back to the
//   keyframe's while BASS plays on what it played; StartCombat and StopCombat do nothing when the flag already says
//   so, so a seek from a fight back to before it kept the fight's music until the next fight came and went.
// So Kept(), before the restore, notes the loops' channels (and pauses them, as FTL's pause does) and the music as BASS
// plays it; PutBack(), after it, forgets each of the keyframe's loop channels that has stopped or is fading out (the
// next tick's UpdateSoundLoop starts the loop again if its count is up), stops each channel the keyframe doesn't
// know, and puts the music back as BASS plays it: WorldManager::CheckMusic, every tick, then turns the fight's music on
// or off as the game is.
namespace Rewind
{
    namespace Sound
    {
        // SoundControl's fields (FTL 1.6.9's DWARF and 1.6.22's, its SoundControlBASS; 1.6.14's code has 1.6.9's offsets).
#ifndef FTL_1_6_22
        static const int INITIALIZED = 0x00, CURRENT_MUSIC = 0x04, FADING_MUSIC = 0x08, COMBAT_MUSIC = 0x20, SOUND_LOOPS = 0x2c,
                         MUSIC_DELAY = 0x30, MUSIC_STREAMS = 0x34, PLAYLIST = 0x4c, EFFECTS = 0x70, LOOPS = 0xa0, LAST_SYNC = 0xbc;
#else
        static const int INITIALIZED = 0x04, CURRENT_MUSIC = 0x08, FADING_MUSIC = 0x0c, COMBAT_MUSIC = 0x24, SOUND_LOOPS = 0x28,
                         MUSIC_DELAY = 0x2c, MUSIC_STREAMS = 0x30, PLAYLIST = 0x48, EFFECTS = 0x6c, LOOPS = 0x9c, LAST_SYNC = 0xb8;
#endif
        struct Loop   // SoundControl::LoopableSound
        {
            float maxCount;
            std::vector<uint32_t> channels;   // (currentChannels: one at most)
            std::string sound;
            int currentCount;
            bool muteDuringPause;
        };
        struct Sample   // SoundControl::SampleInfo
        {
            uint32_t sample;
            float volume;
            uint32_t lastChannel;
        };
        typedef std::map<std::string, Loop> Loops;
        typedef std::map<std::string, Sample> Samples;
        typedef std::map<std::string, std::pair<uint32_t, uint32_t>> Streams;   // a track's explore and fight streams

        template <typename T> static T &Field(uint8_t *sound, int offset) { return *(T *)(sound + offset); }

        // BASS's calls (bass.dll, FTL's).
        struct Bass
        {
            typedef unsigned long(__stdcall *IsActive)(unsigned long);
            typedef int(__stdcall *IsSliding)(unsigned long, unsigned long);
            typedef int(__stdcall *Stop)(unsigned long);
            typedef int(__stdcall *GetAttribute)(unsigned long, unsigned long, float *);
            typedef unsigned long(__stdcall *SampleChannels)(unsigned long, unsigned long *);
            IsActive isActive = nullptr;
            IsSliding isSliding = nullptr;
            Stop stop = nullptr;
            GetAttribute getAttribute = nullptr;
            SampleChannels sampleChannels = nullptr;
        };
        static const unsigned long STOPPED = 0, PAUSED = 3, VOLUME = 2;   // (BASS_ACTIVE_*, BASS_ATTRIB_VOL)

        static const Bass *Calls()
        {
#ifdef _WIN32
            static Bass bass;
            static bool tried = false;
            if (!tried)
            {
                tried = true;
                if (HMODULE dll = GetModuleHandleA("bass.dll"))
                {
                    bass.isActive = (Bass::IsActive)GetProcAddress(dll, "BASS_ChannelIsActive");
                    bass.isSliding = (Bass::IsSliding)GetProcAddress(dll, "BASS_ChannelIsSliding");
                    bass.stop = (Bass::Stop)GetProcAddress(dll, "BASS_ChannelStop");
                    bass.getAttribute = (Bass::GetAttribute)GetProcAddress(dll, "BASS_ChannelGetAttribute");
                    bass.sampleChannels = (Bass::SampleChannels)GetProcAddress(dll, "BASS_SampleGetChannels");
                }
            }
            return bass.isActive && bass.isSliding && bass.stop && bass.getAttribute && bass.sampleChannels ? &bass : nullptr;
#else
            return nullptr;
#endif
        }

        // FTL's sound control, started with BASS (none: no sound, or 1.6.22 with another backend).
        static uint8_t *Control()
        {
            uint8_t *sound = (uint8_t *)G_->GetSoundControl();
            return sound && sound[INITIALIZED] && Calls() ? sound : nullptr;
        }

        // A channel that sounds or will again: neither stopped nor fading out (a loop's only slide is its end).
        static bool Alive(const Bass *bass, uint32_t channel)
        {
            return channel && bass->isActive(channel) != STOPPED && !bass->isSliding(channel, VOLUME);
        }

        Track TrackNow()
        {
            uint8_t *sound = Control();
            if (!sound) return Track{false, 0, 0};
            return Track{true, Field<int>(sound, CURRENT_MUSIC), Field<uint32_t>(sound, LAST_SYNC)};
        }

        void PutTrack(const Track &track)
        {
            uint8_t *sound = Control();
            if (!track.known || !sound) return;
            Field<int>(sound, CURRENT_MUSIC) = track.current;
            Field<uint32_t>(sound, LAST_SYNC) = track.sync;
        }

        FightHeld::FightHeld(bool held) : flag(nullptr), was(false)
        {
#ifdef _WIN32
            const int fight = COMBAT_MUSIC;
#else
            const int fight = 0x10;   // (FTL.amd64's SoundControl has no BASS fields before it)
#endif
            uint8_t *sound = held ? (uint8_t *)G_->GetSoundControl() : nullptr;
            if (!sound) return;
            flag = (bool *)(sound + fight);
            was = *flag;
            *flag = false;
        }

        FightHeld::~FightHeld()
        {
            if (flag) *flag = was;
        }

        Keep Kept()
        {
            Keep keep;
            std::memset(&keep, 0, sizeof keep);
            uint8_t *sound = Control();
            if (!sound) return keep;
            keep.known = true;
            for (const auto &loop : Field<Loops>(sound, LOOPS))
            {
                for (uint32_t channel : loop.second.channels)
                {
                    if (keep.channels < Keep::CHANNELS) keep.channel[keep.channels++] = channel;
                }
            }
            ((SoundControl *)sound)->PauseLoops(true);
            const std::string &fading = Field<std::string>(sound, FADING_MUSIC);
            const std::vector<std::string> &playlist = Field<std::vector<std::string>>(sound, PLAYLIST);
            keep.music = fading.size() < Keep::NAME && playlist.size() <= Keep::TRACKS;
            for (const std::string &track : playlist) keep.music = keep.music && track.size() < Keep::NAME;
            if (!keep.music) return keep;
            std::strcpy(keep.fadingMusic, fading.c_str());
            keep.tracks = (int)playlist.size();
            for (int i = 0; i < keep.tracks; ++i) std::strcpy(keep.track[i], playlist[i].c_str());
            keep.currentMusic = Field<int>(sound, CURRENT_MUSIC);
            keep.combatMusic = Field<bool>(sound, COMBAT_MUSIC);
            keep.musicDelay = Field<float>(sound, MUSIC_DELAY);
            keep.lastSync = Field<uint32_t>(sound, LAST_SYNC);
            return keep;
        }

        void PutBack(const Keep &keep)
        {
            uint8_t *sound = Control();
            if (!keep.known || !sound) return;
            if (Config("sound_restore") == "off") return;   // (the control: the loops only paused, as before 0.5)
            const Bass *bass = Calls();
            uint32_t held[Keep::CHANNELS];
            int heldCount = 0, forgotten = 0, stopped = 0;
            for (auto &loop : Field<Loops>(sound, LOOPS))
            {
                std::vector<uint32_t> &channels = loop.second.channels;
                for (size_t i = 0; i < channels.size();)
                {
                    if (Alive(bass, channels[i]))
                    {
                        if (heldCount < Keep::CHANNELS) held[heldCount++] = channels[i];
                        ++i;
                        continue;
                    }
                    if (channels[i] && bass->isActive(channels[i]) != STOPPED) bass->stop(channels[i]);
                    channels.erase(channels.begin() + i);   // (as UpdateSoundLoop's end of a loop: no allocation)
                    --Field<int>(sound, SOUND_LOOPS);
                    ++forgotten;
                }
            }
            for (int i = 0; i < keep.channels; ++i)
            {
                bool known = false;
                for (int j = 0; j < heldCount && !known; ++j) known = held[j] == keep.channel[i];
                if (known || bass->isActive(keep.channel[i]) == STOPPED) continue;
                bass->stop(keep.channel[i]);
                ++stopped;
            }
            bool combat = Field<bool>(sound, COMBAT_MUSIC);
            if (keep.music)
            {
                // (FTL's operator new, the arena's, for any name longer than a string holds itself: as the game's would.)
                Field<std::string>(sound, FADING_MUSIC).assign(keep.fadingMusic);
                std::vector<std::string> &playlist = Field<std::vector<std::string>>(sound, PLAYLIST);
                playlist.resize(keep.tracks);
                for (int i = 0; i < keep.tracks; ++i) playlist[i].assign(keep.track[i]);
                Field<int>(sound, CURRENT_MUSIC) = keep.currentMusic;
                Field<bool>(sound, COMBAT_MUSIC) = keep.combatMusic;
                Field<float>(sound, MUSIC_DELAY) = keep.musicDelay;
                Field<uint32_t>(sound, LAST_SYNC) = keep.lastSync;
            }
            if (forgotten || stopped || (keep.music && combat != keep.combatMusic))
            {
                Log("Sound: after the restore, %d of the keyframe's loops gone quiet (started again by the next tick), %d loops "
                    "of later stopped%s", forgotten, stopped,
                    keep.music && combat != keep.combatMusic ? (keep.combatMusic ? "; the fight's music kept on (the game's "
                                                                                   "music checks turn it off)"
                                                                                 : "; the fight's music kept off (the game's "
                                                                                   "music checks turn it on)")
                                                             : "");
            }
        }

        void StopLoops()
        {
            uint8_t *sound = (uint8_t *)G_->GetSoundControl();
            if (!sound) return;
            int stopped = 0;
            if (Control())
            {
                // (BASS: each loop's channel stopped at once, paused or not, and forgotten as UpdateSoundLoop's end of a
                // loop forgets it; its count 0, so the next run's first fire starts it again.)
                const Bass *bass = Calls();
                for (auto &loop : Field<Loops>(sound, LOOPS))
                {
                    std::vector<uint32_t> &channels = loop.second.channels;
                    while (!channels.empty())
                    {
                        if (channels.back() && bass->isActive(channels.back()) != STOPPED) bass->stop(channels.back());
                        channels.pop_back();
                        --Field<int>(sound, SOUND_LOOPS);
                        ++stopped;
                    }
                    loop.second.currentCount = 0;
                }
            }
            else
            {
                // (Another backend: FTL's own way, each loop's count down to none: it fades out. Unpaused first, as a
                // paused channel's fade would wait for the next run's unpause.)
                static const char *const NAMES[] = {"fire", "airLeak", "repair", "extinguish", "nebula", "healing", "brawling", "distress"};
                SoundControl *control = (SoundControl *)sound;
                control->PauseLoops(false);
                for (const char *name : NAMES) control->UpdateSoundLoop(name, 0.f);
                stopped = -1;
            }
            if (stopped) Log("Sound: the run's loops stopped (%s)", stopped < 0 ? "faded out" : std::to_string(stopped).c_str());
        }

    }
}
