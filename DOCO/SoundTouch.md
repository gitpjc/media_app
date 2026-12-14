
The SoundTouch audio processing library (used for changing tempo, pitch, and playback rate independently) is open-source in C++ and hosted on the SoundTouch Audio Processing Library repository (with release tarballs on Surina.net). A compiled Android/ijkplayer fork is also available in the bilibili/soundtouch repository. [1] (https://github.com/bilibili/soundtouch), [2] (https://codeberg.org/soundtouch/soundtouch), [3] (https://www.surina.net/soundtouch/sourcecode.html)

[SoundTouch](https://codeberg.org/soundtouch/soundtouch)   
[Soundtouch Mobile](https://github.com/bilibili/soundtouch)   

Building from Source (Linux / macOS)

In the soundtouch source directory, run: [1] (https://github.com/bilibili/soundtouch)
bash
./bootstrap
./configure
make
sudo make install
Use code with caution.
On macOS with Homebrew, you can also install it directly via brew install sound-touch. [1] (https://formulae.brew.sh/formula/sound-touch)

Command-Line Example (soundstretch)

Building SoundTouch includes the soundstretch utility for .wav files: [1] (https://www.surina.net/soundtouch/), [2] (https://codeberg.org/soundtouch/soundtouch)
• Change tempo and pitch: soundstretch input.wav output.wav -tempo=+15 -pitch=-3
• Adjust tuning (e.g., 440 Hz to 432 Hz, about -0.318 semitones): soundstretch input.wav output.wav -pitch=-0.318
• Detect BPM and match tempo: soundstretch input.wav output.wav -bpm=100 [1] (https://github.com/bilibili/soundtouch), [2] (https://codeberg.org/soundtouch/soundtouch)

C++ Usage Example

cpp
#include "SoundTouch.h"
using namespace soundtouch;

SoundTouch st;
st.setSampleRate(44100);
st.setChannels(2);
st.setTempoChange(10.0);   // +10% tempo, pitch unchanged
st.setPitchSemiTones(-2.0); // lower pitch by 2 semitones

// Feed interleaved sample floats:
// st.putSamples(sampleBuffer, numSamples);
// Read processed samples:
// uint nReceived = st.receiveSamples(outBuffer, maxSamples);
Use code with caution.
Are you looking for C++ integration details, bindings for another language (like C#, Java, or Python), or something else like Bose SoundTouch speaker API/error codes? Let me know so I can point you to the right snippet or setup steps.

