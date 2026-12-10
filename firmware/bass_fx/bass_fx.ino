// Includes
// Use OPAMP.h to control the UNO R4's on-chip op-amp.
#include <OPAMP.h>
#include <FspTimer.h> // hardware timer that fires once per audio sample

// Pin map
// A1: piezo to OPAMP+. Jumper A2 (OPAMP−) to A3 (OPAMP OUT) for unity gain.
// A3: op-amp output into the ADC. A0: DAC output to the speaker circuit.
const uint8_t PIN_AUDIO_IN = A3;
const uint8_t PIN_AUDIO_OUT = A0; // DAC
// 2-position switch: common lug to GND, throws to A4 and A5. LOW = selected.
const uint8_t PIN_SWITCH_A = A4;
const uint8_t PIN_SWITCH_B = A5; // the other throw; A4 alone tells the position

// Constants
// Set a fixed sample rate and a 14-bit ADC depth; 8192 is nominal silence.
constexpr float SAMPLE_RATE_HZ = 16000.0f; // bass needs far less; leaves time for effects
const uint8_t ADC_BITS = 14;
const uint8_t DAC_BITS = 12;
const int32_t ADC_MID = 8192; // swap in the measured silence reading
const int32_t DAC_MID = 2048;
const uint8_t BLOCK_SIZE = 16; // 1 ms at 16 kHz; total in-to-out latency is 2 blocks

// Dynamic gain: boost quiet playing, turn down loud playing, aim output peaks at AGC_TARGET.
const float AGC_TARGET = 6000.0f;  // output peak goal; ±8191 is full scale before the DAC
const float AGC_MAX_GAIN = 8.0f;   // ceiling, so silence/noise isn't boosted endlessly
const float AGC_ATTACK = 0.01f;    // per sample, ~6 ms: how fast gain drops on a loud hit
const float AGC_RELEASE = 0.0001f; // per sample, ~0.6 s: how fast gain recovers after

// Switch on A4: dynamic gain → dry + O2 octave → LPF.
// Switch on A5: dynamic gain → dry + O3 octave → echo.
const float LPF_HZ = 2000.0f;  // cuts string clank and the octave's fizzy edges; lower = darker
const float OCTAVE_MIX = 0.7f; // octave voice level relative to dry

// Echo: one delay line fed back into itself, so each repeat is quieter than the last.
constexpr float ECHO_MS = 50.0f;  // time between repeats; max ~750 before RAM runs out
const float ECHO_FEEDBACK = 0.4f; // each repeat's level vs the one before (keep < 1)
const float ECHO_MIX = 0.5f;      // repeats' level relative to dry

// O2 flip-flop octave down: flip the sign every other cycle, like a Boss OC-2.
const float O2_DETECT_HZ = 250.0f;  // low-pass on the detector so harmonics don't add crossings
const float O2_HYSTERESIS = 300.0f; // crossing must clear ±this; raise if it chatters on noise

// O3 delay-line pitch shifter: two read heads sweep a buffer, crossfaded.
const float O3_RATIO = 0.5f;    // 0.5 = octave down, 2.0 = octave up
const float O3_WINDOW = 800.0f; // samples (50 ms); ≥ 2 cycles of low E (41 Hz)

constexpr uint16_t ECHO_LEN = ECHO_MS * SAMPLE_RATE_HZ / 1000.0f;
int16_t echoBuf[ECHO_LEN]; // int16, not float: half the RAM for the longest buffer
uint16_t echoPos = 0;      // oldest sample = the one to play now, then overwrite

FspTimer sampleTimer;
void sampleTick(timer_callback_args_t *args); // defined in the callback section below

// Double buffers: the timer fills/plays one block while loop() processes the other.
// volatile because both the timer interrupt and loop() touch them.
volatile int16_t inBlock[2][BLOCK_SIZE];
volatile int16_t outBlock[2][BLOCK_SIZE];
volatile uint8_t activeBlock = 0; // block the timer is using right now
volatile int8_t readyBlock = -1;  // block waiting for loop(), or -1 if none
volatile uint32_t overruns = 0;   // blocks loop() didn't finish in time
uint8_t sampleIndex = 0;          // only the timer touches this
bool switchOnA = false;           // switch position, read once per block
int16_t peakSample = 0;           // largest |input| since the last print
uint32_t lastPrintMs = 0;
float envelope = 0.0f; // smoothed |input| level the gain follows
float gain = 1.0f;     // current dynamic gain, printed for tuning

// Circular buffer of past samples with fractional (interpolated) reads.
// Used by the O3 pitch shifter; delay and reverb can reuse it.
const uint16_t DELAY_LEN = 1024; // power of 2 so wrap-around is a bit mask; 64 ms at 16 kHz
struct DelayLine
{
    float buf[DELAY_LEN] = {0};
    uint16_t pos = 0; // index of the newest sample

    void write(float x)
    {
        pos = (pos + 1) & (DELAY_LEN - 1);
        buf[pos] = x;
    }

    // delay in samples, 0 to DELAY_LEN - 2; fractional delays blend two neighbors.
    float read(float delay) const
    {
        float readPos = pos - delay;
        if (readPos < 0)
            readPos += DELAY_LEN;
        uint16_t whole = (uint16_t)readPos;
        float frac = readPos - whole;
        uint16_t i0 = whole & (DELAY_LEN - 1); // mask: float rounding can land exactly on DELAY_LEN
        uint16_t i1 = (i0 + 1) & (DELAY_LEN - 1);
        return buf[i0] + (buf[i1] - buf[i0]) * frac;
    }
};

// LPF: 2nd-order Butterworth biquad, coefficients set in setup() from LPF_HZ.
float lpB0, lpB1, lpB2, lpA1, lpA2;
float lpX1 = 0, lpX2 = 0, lpY1 = 0, lpY2 = 0; // previous two inputs and outputs

float o2Detect = 0.0f; // low-passed copy of the input that the detector watches
bool o2Armed = false;  // went below −hysteresis, waiting for the next upward crossing
float o2Sign = 1.0f;   // flips every upward crossing → every other cycle is inverted

DelayLine o3Line;
float o3Phase = 0.0f; // 0..1 position of read head 1 through the window

// Setup
// Enable the op-amp in high-speed mode (OPAMP_SPEED_HIGHSPEED), set 14-bit ADC
// and 12-bit DAC resolution, then start the sample timer at the chosen rate.
void setup()
{
    Serial.begin(115200);
    OPAMP.begin(OPAMP_SPEED_HIGHSPEED);
    analogReadResolution(ADC_BITS);
    analogWriteResolution(DAC_BITS);
    pinMode(PIN_SWITCH_A, INPUT_PULLUP);
    pinMode(PIN_SWITCH_B, INPUT_PULLUP);

    // Audio EQ Cookbook low-pass, Q = 0.7071 (Butterworth: flattest passband).
    float w0 = 2.0f * PI * LPF_HZ / SAMPLE_RATE_HZ;
    float alpha = sinf(w0) / (2.0f * 0.7071f);
    float cosw = cosf(w0);
    float a0 = 1.0f + alpha;
    lpB0 = (1.0f - cosw) / 2.0f / a0;
    lpB1 = (1.0f - cosw) / a0;
    lpB2 = lpB0;
    lpA1 = -2.0f * cosw / a0;
    lpA2 = (1.0f - alpha) / a0;

    uint8_t timerType;
    int8_t timerChannel = FspTimer::get_available_timer(timerType);
    // force grab a timer
    if (timerChannel < 0)
        timerChannel = FspTimer::get_available_timer(timerType, true);
    sampleTimer.begin(TIMER_MODE_PERIODIC, timerType, timerChannel, SAMPLE_RATE_HZ, 0.0f, sampleTick);
    sampleTimer.setup_overflow_irq();
    sampleTimer.open();
    sampleTimer.start();
}

// Sample timer callback
// Read A3 and subtract the ADC midpoint. Apply the effect, scale to the
// 12-bit range, add the DAC midpoint (2048), and write to A0.
void sampleTick(timer_callback_args_t *args)
{
    int16_t sample = analogRead(PIN_AUDIO_IN) - ADC_MID; // centered, about ±8192
    inBlock[activeBlock][sampleIndex] = sample;

    // 14-bit math → 12-bit DAC: drop 2 bits, re-center, clamp to the DAC's range.
    int32_t out = (outBlock[activeBlock][sampleIndex] >> 2) + DAC_MID;
    if (out < 0)
        out = 0;
    if (out > 4095)
        out = 4095;
    analogWrite(PIN_AUDIO_OUT, out);

    // flip to other block if we have used up all 16 samples
    if (++sampleIndex == BLOCK_SIZE)
    {
        sampleIndex = 0;
        if (readyBlock >= 0)
            overruns++; // loop() never picked up the previous block
        readyBlock = activeBlock;
        activeBlock ^= 1;
    }
}

// Effects processing
// Keep effect state and signed-sample processing here, separate from pin I/O.
// Turns one block of input into one block of output.
// switchOnA picks the effect chain (see the constants section).

float lowPass(float x)
{
    float y = lpB0 * x + lpB1 * lpX1 + lpB2 * lpX2 - lpA1 * lpY1 - lpA2 * lpY2;
    lpX2 = lpX1;
    lpX1 = x;
    lpY2 = lpY1;
    lpY1 = y;
    return y;
}

// O2: multiply the signal by ±1, flipping at every other upward zero crossing.
// Two input cycles become one output cycle: an octave down. Single notes only.
float octaveFlipFlop(float x)
{
    o2Detect += (x - o2Detect) * (2.0f * PI * O2_DETECT_HZ / SAMPLE_RATE_HZ);
    if (o2Detect < -O2_HYSTERESIS)
        o2Armed = true;
    else if (o2Armed && o2Detect > O2_HYSTERESIS)
    {
        o2Armed = false;
        o2Sign = -o2Sign;
    }
    return x * o2Sign;
}

// O3: two read heads move through the buffer at O3_RATIO speed. Each fades out
// before it jumps back, and they're half a window apart so one is always audible.
float octaveShift(float x)
{
    o3Line.write(x);
    o3Phase += (1.0f - O3_RATIO) / O3_WINDOW;
    if (o3Phase >= 1.0f)
        o3Phase -= 1.0f;
    if (o3Phase < 0.0f)
        o3Phase += 1.0f;
    float phase2 = o3Phase + 0.5f;
    if (phase2 >= 1.0f)
        phase2 -= 1.0f;
    float fade1 = 1.0f - fabsf(2.0f * o3Phase - 1.0f); // triangle: 0 at the jump, 1 mid-window
    float fade2 = 1.0f - fabsf(2.0f * phase2 - 1.0f);  // fade1 + fade2 is always 1
    return fade1 * o3Line.read(o3Phase * O3_WINDOW) + fade2 * o3Line.read(phase2 * O3_WINDOW);
}

// Echo: play what went in ECHO_MS ago, then store the input plus part of that repeat.
float echo(float x)
{
    float delayed = echoBuf[echoPos];
    echoBuf[echoPos] = constrain(x + ECHO_FEEDBACK * delayed, -32767.0f, 32767.0f);
    if (++echoPos == ECHO_LEN)
        echoPos = 0;
    return x + ECHO_MIX * delayed;
}

void processBlock(const volatile int16_t *in, volatile int16_t *out)
{
    for (uint8_t i = 0; i < BLOCK_SIZE; i++)
    {
        float x = in[i];
        float level = fabsf(x);
        // Rise fast on loud hits, fall slowly after, so gain doesn't pump on every wave.
        envelope += (level - envelope) * (level > envelope ? AGC_ATTACK : AGC_RELEASE);
        gain = min(AGC_MAX_GAIN, AGC_TARGET / max(envelope, 1.0f));
        x *= gain;

        float y;
        if (switchOnA)
        {
            y = lowPass(x + OCTAVE_MIX * octaveFlipFlop(x)); // LPF after O2 smooths its edges too
            y *= 1.0f / (1.0f + OCTAVE_MIX);                 // headroom: dry + octave at peak can't clip
        }
        else
        {
            y = lowPass(x + OCTAVE_MIX * octaveFlipFlop(x)); // LPF after O2 smooths its edges too

            y = echo(x + OCTAVE_MIX * octaveShift(x));
            y *= 1.0f / ((1.0f + OCTAVE_MIX) * (1.0f + ECHO_MIX)); // headroom incl. the repeats
        }
        // Clamp so a hit sharper than the attack can't overflow int16 or wrap the DAC.
        out[i] = constrain(y, -8191.0f, 8191.0f);
    }
}

// Main loop
// Reserve it for non-audio work so the timer keeps audio sampling regular.
void loop()
{
    if (readyBlock < 0)
        return;
    uint8_t block = readyBlock;
    switchOnA = digitalRead(PIN_SWITCH_A) == LOW;
    processBlock(inBlock[block], outBlock[block]);
    for (uint8_t i = 0; i < BLOCK_SIZE; i++)
    {
        int16_t s = abs(inBlock[block][i]);
        if (s > peakSample)
            peakSample = s;
    }
    readyBlock = -1;

    // Once a second, after the block is handed back, so printing can't cause an overrun.
    if (millis() - lastPrintMs >= 1000)
    {
        lastPrintMs = millis();
        // One write: each Serial.print call is its own USB flush, and six of them overran.
        char line[96];
        int len = snprintf(line, sizeof line, "overruns: %lu  peak: %d  gain: %d.%02d  A4: %d  A5: %d\r\n",
                           (unsigned long)overruns, peakSample, (int)gain, (int)(gain * 100) % 100,
                           digitalRead(PIN_SWITCH_A), digitalRead(PIN_SWITCH_B));
        Serial.write(line, len);
        peakSample = 0;
    }
}
