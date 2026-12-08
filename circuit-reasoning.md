# Piezo input circuit: why each part is there

Diagram: [`circuit.svg`](circuit.svg). The diagram shows optional parts faded inside a dotted box.

The circuit turns the piezo pickup's weak signal into something the Arduino UNO R4 Minima's ADC can read accurately, without losing the bass.

| Part | Value | Status |
|---|---|---|
| Piezo pickup + jack | — | Required |
| Rs | 10 kΩ | Required (protection) |
| R1, R2 | 100 kΩ each | Required |
| Rb | 2.2 MΩ (10 MΩ if the pickup measures under ~3 nF) | Required |
| Cf | 10 µF electrolytic | Optional |
| Op-amp + A2→A3 jumper | on-chip | Required |
| Gain stage: Rg2, Rg1, Cg (replaces the jumper) | 47 kΩ, 10 kΩ, 10 µF electrolytic | Optional |
| Ra, Ca | 1 kΩ, 10 nF ceramic | Optional |
| ADC | on-chip, pin A4 (A3 if Ra/Ca skipped) | Required |

## ① Piezo pickup and jack — required

The piezo crystal makes a small voltage when the string squeezes it. Electrically it behaves like a voltage source in series with a small capacitor, $C_p$ (typically 1–20 nF). On the jack, the tip carries the signal and the sleeve goes to Arduino GND.

Measure $C_p$ with a multimeter in capacitance mode across tip and sleeve, with the cable you'll actually use connected. That number determines Rb.

## ① Rs, 10 kΩ — required (protection)

A hard hit can make a piezo spike to several volts, beyond the 0–5 V a pin can take. The pin has tiny internal protection diodes that clamp those spikes, and Rs limits the current through them so they don't burn out.

Rs has no effect on the sound, because it's tiny compared to Rb and the op-amp input. The circuit would work without it, but it's the cheapest part on the board and protects the Arduino, so keep it.

## ② R1 and R2, 100 kΩ each — required

The piezo swings above and below 0 V, but the ADC can only read 0–5 V. Anything below 0 V would be chopped off, which distorts every note.

Two equal resistors from 5 V to GND split the supply in half, making about 2.5 V at the point between them. This **bias** voltage becomes the center the audio wiggles around, so the whole wave fits in the ADC's window.

This doesn't halve the ADC's range. After you subtract the silence value in code, the downswing uses −8192 to 0 and the upswing uses 0 to +8191.

## ② Cf, 10 µF — optional

The intended job of Cf is to smooth noise on the 5 V rail out of the 2.5 V bias. In this circuit, Rb and the piezo's own $C_p$ already form a low-pass filter on that same path. Its cutoff is about 7 Hz with a 10 nF pickup and about 72 Hz with 1 nF, so power-bank switching noise (kHz) is already heavily cut.

There's also partial cancellation: by default the ADC measures against the same 5 V rail, so rail noise shifts the bias and the ADC's measuring scale together.

**Rule:** build without Cf. Add it if you hear steady hiss or whine when nothing is playing. It's an electrolytic capacitor, so it's polarized: the stripe (−) goes to GND.

## ② Rb, 2.2 MΩ — required, and the key part for bass

Rb carries the 2.5 V bias to A1. Its size is what keeps the bass.

The piezo holds charge like a capacitor, and Rb is the path that charge drains through. Slow vibrations (low notes) give the charge time to leak away during each swing, which weakens the bass. A bigger Rb means a slower leak. The cutoff below which the signal fades is:

$$f_c = \frac{1}{2\pi \cdot R_b \cdot C_p}$$

| $C_p$ | Rb 2.2 MΩ | Rb 10 MΩ |
|---|---|---|
| 1 nF | 72 Hz (too high) | 16 Hz |
| 5 nF | 14 Hz | 3 Hz |
| 10 nF | 7 Hz | 1.6 Hz |

Aim for 20 Hz or lower; low E on a bass is 41 Hz.

Why not wire the R1/R2 midpoint straight to A1? The divider looks like 50 kΩ to the piezo, which with 10 nF puts the cutoff around 320 Hz and removes every bass fundamental.

Rb doesn't change the bias voltage, because almost no current flows into the op-amp input, so almost no voltage is lost across Rb.

## ③ Op-amp follower: on-chip, A1/A2/A3 plus a jumper — required

Each ADC reading briefly connects a tiny capacitor inside the chip to the pin and pulls a little current to fill it. The piezo can't supply that current, so its voltage would dip with every reading and the constant drain would also undo Rb's work.

An op-amp drives its output up when **+** is above **−**, and down when **+** is below **−**. The jumper from A3 (output) to A2 (**−**) makes the output chase the **+** input until they match. That setup is called a **follower**: the output equals the input.

- The **+** input (A1) draws almost no current, so the piezo is undisturbed.
- The output (A3) is powered by the Arduino's 5 V supply, so it can feed the ADC without sagging.

Enable it in the sketch with `OPAMP.begin(OPAMP_SPEED_HIGHSPEED)`. If the jumper is missing or the op-amp isn't started, A3 won't follow A1.

## ③b Gain stage: Rg2, Rg1, Cg — optional (replaces the jumper)

**Why you might need it.** The follower passes the piezo's signal through at its original size. If that signal is small, it uses only a small slice of the ADC's 16384 steps. At ±100 mV, for example:

$$\frac{0.1\text{ V}}{5\text{ V}} \times 16384 \approx \pm 330 \text{ steps} \;\Rightarrow\; \approx 660 \text{ steps} \approx 9.4 \text{ bits}$$

That's usable, but the ADC's own noise and rounding become a large share of the signal, so you hear more hiss.

**Why not change the bias instead?** The bias only sets where the wave's center sits; it can't make a small wave bigger. Gain is the only way to fill more of the window.

**How it works.** Remove the A2→A3 jumper and wire:
- **Rg2 (47 kΩ)** from A3 to A2.
- **Rg1 (10 kΩ)** in series with **Cg (10 µF)** from A2 to GND.

The op-amp still drives its output until **−** matches **+**. Now **−** sees only part of the output, the fraction set by the Rg2/Rg1 divider, so the output has to swing bigger to make the two match:

$$\text{gain} = 1 + \frac{R_{g2}}{R_{g1}} = 1 + \frac{47}{10} \approx 5.7$$

±100 mV becomes about ±570 mV, roughly 3700 steps or about 12 bits.

**Why Cg is there.** Without Cg, the 2.5 V bias would also be multiplied by 5.7 and pin the output at the 4.7 V ceiling. Cg blocks steady (DC) voltage, so at DC the circuit acts as a follower and the output stays centered at 2.5 V. Audio passes through Cg, so the audio gets the full gain.

Cg and Rg1 form their own high-pass filter:

$$f = \frac{1}{2\pi \cdot 10\text{ kΩ} \cdot 10\text{ µF}} \approx 1.6 \text{ Hz}$$

That's far below the bass range. If you change Rg1, keep $R_{g1} \cdot C_g \geq 0.1$ s so this corner stays under about 1.6 Hz.

Cg is an electrolytic capacitor, so it's polarized: + toward Rg1/A2, and the − stripe to GND.

**When to use it.** Build the follower first. Print `analogRead` while playing your hardest notes.
- If the swing from 8192 is a few thousand counts or more, skip the gain stage.
- If it's only a few hundred counts, add the gain stage.

**Choosing the gain for your pickup:**
1. Measure the peak voltage: $V_{peak} = \frac{\text{max swing in counts}}{16384} \times 5\text{ V}$.
2. Set gain ≈ $\frac{2.0\text{ V}}{V_{peak}}$. That leaves headroom under the op-amp's ±2.2 V limit around the 2.5 V center.
3. Set $R_{g2} = 10\text{ kΩ} \times (\text{gain} - 1)$, rounded down to a resistor value you have. Too much gain clips the loudest notes.

## ④ Ra and Ca, 1 kΩ + 10 nF — optional

**Anti-aliasing.** The ADC takes snapshots at a fixed sample rate. Any frequency above half that rate gets misread as a fake lower tone (aliasing), and software can't remove it afterward. Ra and Ca form a low-pass filter at about 16 kHz to block those frequencies.

**Reservoir.** Ca also gives the ADC a small charge reservoir for each snapshot.

**Why optional:** the op-amp output is already low-impedance, so the ADC reads it fine without help. A bass piezo also has little content high enough to alias at a typical audio sample rate.

**Rule:** start without them and read A3 directly. Add them if pick attacks or slaps produce metallic, out-of-tune artifacts. Once added, read A4 instead. If your sample rate ends up under about 32 kHz, lower the cutoff to below half the sample rate.

**Firmware note:** the comments in `firmware/bass_fx/bass_fx.ino` assume A4. Use A3 if you skip Ra/Ca.

## ⑤ ADC: on-chip, read with `analogRead` — required

With `analogReadResolution(14)`, readings run from 0 to 16383, and silence sits near 8192 (the 2.5 V bias). Subtract the silence value in code so the audio is centered on zero.

Quick check after building:
1. The R1/R2 midpoint should read about 2.5 V on a multimeter.
2. A3 should also read about 2.5 V.
3. Printed readings should sit near 8192 at silence and swing around it when you play.

## Not in this diagram

The output stage: DAC (A0) → 1 kΩ + 10 nF low-pass → 4.7 µF series cap with 100 kΩ to GND → 1/4" jack tip → active speaker.
