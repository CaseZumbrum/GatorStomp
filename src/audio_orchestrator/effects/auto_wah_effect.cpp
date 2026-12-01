
/**
 * @file auto_wah_effect.cpp
 * @brief An automatic wah-wah effect
 */

#include "auto_wah_effect.h"

#include <stdexcept>
#include <cmath>
#include <algorithm>

AutoWahEffect::AutoWahEffect(
    unsigned int sample_rate,
    float min_frequency,
    float max_frequency,
    float rate,
    float resonance,
    float sensitivity,
    float wet,
    float dry
)
    : sample_rate(sample_rate),
      min_frequency(min_frequency),
      max_frequency(max_frequency),
      rate(rate),
      resonance(resonance),
      sensitivity(sensitivity),
      wet(wet),
      dry(dry),
      lfo_phase(0.0f),
      attack(0.01f),
      release(0.001f)
{

    attack = 1.0f - std::exp(-1.0f / (0.01f * sample_rate));
    release = 1.0f - std::exp(-1.0f / (0.1f * sample_rate));

    set_min_frequency(min_frequency);
    set_max_frequency(max_frequency);
    set_rate(rate);
    set_resonance(resonance);
    set_sensitivity(sensitivity);
    set_wet(wet);
    set_dry(dry);

    reset();
}

int32_t AutoWahEffect::decode_sample(const uint8_t* data) const
{
    int32_t sample =
        static_cast<int32_t>(data[0]) |
        (static_cast<int32_t>(data[1]) << 8) |
        (static_cast<int32_t>(data[2]) << 16);

    // Sign extend 24-bit PCM
    if (sample & 0x800000)
        sample |= static_cast<int32_t>(0xFF000000);

    return sample;
}

void AutoWahEffect::encode_sample(
    int32_t sample,
    uint8_t* data
) const
{
    sample = std::clamp(
        sample,
        -8388608,
        8388607
    );

    uint32_t value = static_cast<uint32_t>(sample);

    data[0] = value & 0xFF;
    data[1] = (value >> 8) & 0xFF;
    data[2] = (value >> 16) & 0xFF;
}

/**
 * @brief Calculate cutoff based on envelope and LFO
 */
float AutoWahEffect::calculate_cutoff(float input_level)
{
    // Normalize envelope
    float envelope_amount = std::clamp(
        input_level * sensitivity,
        0.0f,
        1.0f
    );

    // LFO sweeps between 0 and 1
    float lfo = (std::sin(lfo_phase) + 1.0f) * 0.5f;

    // Combine envelope response with LFO
    float modulation = std::clamp(
        0.65f * lfo + 0.35f * envelope_amount,
        0.0f,
        1.0f
    );

    // Map modulation to cutoff frequency
    return min_frequency +
        modulation * (max_frequency - min_frequency);
}

void AutoWahEffect::process(
    orchestrator_buffer_t* input,
    orchestrator_buffer_t* output
)
{
    if (!input || !output)
        return;

    constexpr size_t TOTAL_FRAMES =
        ORCHESTRATOR_BUFFER_SIZE / FRAME_BYTES;

    constexpr float TWO_PI = 6.28318530718f;
    constexpr float MAX_SAMPLE = 8388607.0f;

    for (size_t i = 0; i < TOTAL_FRAMES; ++i) {

        // Simple way of getting the average envelope
        float average_envelope =
            (envelope[0] + envelope[1]) * 0.5f;

        // get our cutoff frequency
        float cutoff = calculate_cutoff(average_envelope);

        // Make sure we don't go over nyquist
        cutoff = std::clamp(
            cutoff,
            20.0f,
            static_cast<float>(sample_rate) * 0.45f
        );

        // Get our filter coefficient
        float f = 2.0f * std::sin(
            3.14f * cutoff / sample_rate
        );

        // make sure it's reasonable
        f = std::clamp(f, 0.001f, 0.99f);

        // Filter damping
        float damping = 2.0f * (1.0f - resonance);

        // cover all the channels
        for (size_t channel = 0; channel < CHANNELS; ++channel) {

            size_t offset =
                i * FRAME_BYTES +
                channel * BYTES_PER_SAMPLE;

            int32_t original =
                decode_sample(&(*input)[offset]);

            float sample = static_cast<float>(original);

            // Normalize input
            float normalized = sample / MAX_SAMPLE;

            // Apply envolope
            float magnitude = std::fabs(normalized);

            float coefficient =
                magnitude > envelope[channel]
                    ? attack
                    : release;
            envelope[channel] +=
                coefficient *
                (magnitude - envelope[channel]);

            // Low pass version of sample
            low[channel] += f * band[channel];

            // high pass version of sample
            float high =
                normalized -
                low[channel] -
                damping * band[channel];

            band[channel] += f * high;

            // Handle resonance
            float filtered =
                low[channel] +
                resonance * band[channel];

            // Mix dry and wet signals
            float result =
                dry * normalized +
                wet * filtered;

            // Convert back to 24-bit PCM
            int32_t output_sample =
                static_cast<int32_t>(
                    std::round(result * MAX_SAMPLE)
                );

            encode_sample(
                output_sample,
                &(*output)[offset]
            );
        }

        // Advance envolope phase
        lfo_phase += TWO_PI * rate / sample_rate;

        // phase wraps around every two pi
        if (lfo_phase >= TWO_PI)
            lfo_phase -= TWO_PI;
    }
}


void AutoWahEffect::reset()
{
    // reset the envelope for each channel
    for (size_t i = 0; i < CHANNELS; ++i) {
        envelope[i] = 0.0f;
        low[i] = 0.0f;
        band[i] = 0.0f;
    }

    lfo_phase = 0.0f;
}

void AutoWahEffect::tweak(uint8_t index, int8_t value)
{
    switch (index) {
        case 0:
            set_min_frequency(
                min_frequency + value * 5.0f
            );
            break;

        case 1:
            set_max_frequency(
                max_frequency + value * 10.0f
            );
            break;

        case 2:
            set_rate(
                rate + value * 0.05f
            );
            break;

        case 3:
            set_resonance(
                resonance + value / 127.0f
            );
            break;

        default:
            break;
    }
}

void AutoWahEffect::set_min_frequency(float frequency)
{
    // don't let min frequency go above nyquist
    min_frequency = std::clamp(
        frequency,
        20.0f,
        static_cast<float>(sample_rate) * 0.4f
    );

    if (min_frequency > max_frequency)
        max_frequency = min_frequency;
}

void AutoWahEffect::set_max_frequency(float frequency)
{
    // don't let max frequency go above nyquist
    max_frequency = std::clamp(
        frequency,
        min_frequency,
        static_cast<float>(sample_rate) * 0.45f
    );
}

void AutoWahEffect::set_rate(float rate)
{
    this->rate = std::clamp(rate, 0.1f, 10.0f);
}

void AutoWahEffect::set_resonance(float resonance)
{
    this->resonance = std::clamp(
        resonance,
        0.0f,
        0.95f
    );
}

void AutoWahEffect::set_sensitivity(float sensitivity)
{
    this->sensitivity = std::clamp(
        sensitivity,
        0.1f,
        10.0f
    );
}

void AutoWahEffect::set_wet(float wet)
{
    this->wet = std::clamp(wet, 0.0f, 1.0f);
}

void AutoWahEffect::set_dry(float dry)
{
    this->dry = std::clamp(dry, 0.0f, 1.0f);
}
