#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <string>

using namespace std;

#pragma pack(push, 1)
struct WavHeader {
    char chunkId[4] = {'R', 'I', 'F', 'F'};
    uint32_t chunkSize = 0;
    char format[4] = {'W', 'A', 'V', 'E'};
    char subchunk1Id[4] = {'f', 'm', 't', ' '};
    uint32_t subchunk1Size = 16;
    uint16_t audioFormat = 1;
    uint16_t numChannels = 1;
    uint32_t sampleRate = 44100;
    uint32_t byteRate = 88200;
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    char subchunk2Id[4] = {'d', 'a', 't', 'a'};
    uint32_t subchunk2Size = 0;
};
#pragma pack(pop)
static_assert(sizeof(WavHeader) == 44);

int16_t clamp_sample(double value) {
    return static_cast<int16_t>(clamp(value, -32768.0, 32767.0));
}

bool read_wav(const string& path, vector<int16_t>& data, uint32_t& rate) {
    ifstream file(path, ios::binary);
    WavHeader header;
    if (!file.read(reinterpret_cast<char*>(&header), sizeof(header)))
        return false;

    if (string(header.chunkId, 4) != "RIFF" ||
        string(header.format, 4) != "WAVE" ||
        string(header.subchunk1Id, 4) != "fmt " ||
        string(header.subchunk2Id, 4) != "data" ||
        header.subchunk1Size != 16 || header.audioFormat != 1 ||
        header.numChannels != 1 || header.bitsPerSample != 16 ||
        header.sampleRate == 0 || header.subchunk2Size % 2 != 0)
        return false;

    rate = header.sampleRate;
    data.resize(header.subchunk2Size / sizeof(int16_t));
    return bool(file.read(reinterpret_cast<char*>(data.data()), header.subchunk2Size));
}

bool write_wav(const string& path, const vector<int16_t>& data, uint32_t rate) {
    ofstream file(path, ios::binary);
    WavHeader header;
    header.sampleRate = rate;
    header.byteRate = rate * 2;
    header.subchunk2Size = data.size() * sizeof(int16_t);
    header.chunkSize = 36 + header.subchunk2Size;

    file.write(reinterpret_cast<const char*>(&header), sizeof(header));
    file.write(reinterpret_cast<const char*>(data.data()), header.subchunk2Size);
    return bool(file);
}

bool make_sine(const string& path, double freq, double seconds, double amp, uint32_t rate) {
    const double PI = 3.141592653589793;
    vector<int16_t> data(rate * seconds);
    for (size_t i = 0; i < data.size(); i++) {
        double value = 32767.0 * amp * sin(2 * PI * freq * i / rate);
        data[i] = clamp_sample(value);
    }
    return write_wav(path, data, rate);
}

void change_volume(vector<int16_t>& data, double volume) {
    for (size_t i = 0; i < data.size(); i++)
        data[i] = clamp_sample(data[i] * volume);
}

void apply_fade(vector<int16_t>& data, size_t fade_samples) {
    fade_samples = min(fade_samples, data.size() / 2);
    if (fade_samples == 0)
        return;

    for (size_t i = 0; i < fade_samples; i++) {
        double k = double(i) / max(size_t(1), fade_samples - 1);
        data[i] = clamp_sample(data[i] * k);
        size_t j = data.size() - 1 - i;
        data[j] = clamp_sample(data[j] * k);
    }
}

int main() {
    uint32_t rate = 44100;
    vector<int16_t> data;

    if (!make_sine("input.wav", 440, 10, 0.03, rate) ||
        !read_wav("input.wav", data, rate)) {
        cerr << "Input error\n";
        return 1;
    }

    cout << "Sample rate: " << rate << " Hz\n";
    cout << "Samples: " << data.size() << '\n';

    change_volume(data, 12.0);
    if (!write_wav("volume.wav", data, rate))
        return 1;

    apply_fade(data, 4 * rate);
    if (!write_wav("output.wav", data, rate))
        return 1;

    if (!make_sine("clipping.wav", 440, 10, 2.0, rate))
        return 1;

    cout << "WAV files created\n";
    return 0;
}
