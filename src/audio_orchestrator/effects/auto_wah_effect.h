
 /**
 * @file auto_wah_effect.h
 * @brief An automatic wah-wah effect
 */

#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <cmath>

#include "effect.h"

/** @brief Class for the auto wah effect */
class AutoWahEffect : public Effect {
public:
    /**
     * @brief Constructor
     * @param sample_rate audio sample rate
     * @param min_frequency minimum filter cutoff frequency
     * @param max_frequency maximum filter cutoff frequency
     * @param rate speed of the wah sweep in Hz
     * @param resonance filter resonance
     * @param sensitivity envelope sensitivity
     * @param wet filtered signal volume
     * @param dry original signal volume
     */
    AutoWahEffect(
        unsigned int sample_rate = 44100,
        float min_frequency = 300.0f,
        float max_frequency = 2000.0f,
        float rate = 2.0f,
        float resonance = 0.7f,
        float sensitivity = 2.0f,
        float wet = 1.0f,
        float dry = 0.0f
    );

    /** @brief Reset filter and modulation state */
    void reset();

    void set_min_frequency(float frequency);
    void set_max_frequency(float frequency);
    void set_rate(float rate);
    void set_resonance(float resonance);
    void set_sensitivity(float sensitivity);
    void set_wet(float wet);
    void set_dry(float dry);

    /**
     * @brief Process an audio buffer
     */
    void process(
        orchestrator_buffer_t* input,
        orchestrator_buffer_t* output
    ) override;

    /**
     * @brief Tweaks effect parameters
     * @param index
     *        0: min frequency
     *        1: max frequency
     *        2: sweep rate
     *        3: resonance
     */
    void tweak(
        uint8_t index,
        int8_t value
    ) override;

private:
    static constexpr size_t CHANNELS = 2;
    static constexpr size_t BYTES_PER_SAMPLE = 3;
    static constexpr size_t FRAME_BYTES =
        CHANNELS * BYTES_PER_SAMPLE;

    unsigned int sample_rate;

    float min_frequency;
    float max_frequency;
    float rate;
    float resonance;
    float sensitivity;
    float wet;
    float dry;

    // LFO phase
    float lfo_phase;

    // Envelope follower
    float envelope[CHANNELS];

    // Envelope smoothing coefficients
    float attack;
    float release;

    // State-variable filter states
    float low[CHANNELS];
    float band[CHANNELS];

    int32_t decode_sample(const uint8_t* data) const;

    void encode_sample(
        int32_t sample,
        uint8_t* data
    ) const;

    float calculate_cutoff(float input_level);
};
