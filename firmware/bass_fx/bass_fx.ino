// Includes
// Use OPAMP.h to control the UNO R4's on-chip op-amp.

// Pin map
// A1: piezo to OPAMP+. Jumper A2 (OPAMP−) to A3 (OPAMP OUT) for unity gain.
// A4: filtered op-amp output into the ADC. A0: DAC output to the speaker circuit.

// Constants
// Set a fixed sample rate and a 14-bit ADC depth; 8192 is nominal silence.

// Setup
// Enable the op-amp in high-speed mode (OPAMP_SPEED_HIGHSPEED), set 14-bit ADC
// and 12-bit DAC resolution, then start the sample timer at the chosen rate.

// Sample timer callback
// Read A4 and subtract the ADC midpoint. Apply the effect, scale to the
// 12-bit range, add the DAC midpoint (2048), and write to A0.

// Effects processing
// Keep effect state and signed-sample processing here, separate from pin I/O.

// Main loop
// Reserve it for non-audio work so the timer keeps audio sampling regular.
