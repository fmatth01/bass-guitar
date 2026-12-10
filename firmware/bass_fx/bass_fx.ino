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
const float SAMPLE_RATE_HZ = 16000.0f; // bass needs far less; leaves time for effects
const uint8_t ADC_BITS = 14;
const uint8_t DAC_BITS = 12;
const int32_t ADC_MID = 8192; // swap in the measured silence reading
const int32_t DAC_MID = 2048;
const uint8_t BLOCK_SIZE = 16; // 1 ms at 16 kHz; total in-to-out latency is 2 blocks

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

// Setup
// Enable the op-amp in high-speed mode (OPAMP_SPEED_HIGHSPEED), set 14-bit ADC
// and 12-bit DAC resolution, then start the sample timer at the chosen rate.
void setup()
{
    OPAMP.begin(OPAMP_SPEED_HIGHSPEED);
    analogReadResolution(ADC_BITS);
    analogWriteResolution(DAC_BITS);
    pinMode(PIN_SWITCH_A, INPUT_PULLUP);
    pinMode(PIN_SWITCH_B, INPUT_PULLUP);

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
// Turns one block of input into one block of output. Pass-through for now.
// Delay/reverb state (e.g. a circular buffer of past samples) lives here too and
// persists across blocks. switchOnA selects the timbre variant.
void processBlock(const volatile int16_t *in, volatile int16_t *out)
{
    for (uint8_t i = 0; i < BLOCK_SIZE; i++)
        out[i] = in[i];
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
    readyBlock = -1;
}
