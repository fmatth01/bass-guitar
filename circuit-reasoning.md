# Bass circuit: why each part is there

Diagram: [`circuit.svg`](circuit.svg). The diagram shows optional parts faded inside a dotted box.

The circuit turns the piezo pickup's weak signal into something the Arduino UNO R4 Minima's ADC can read accurately without losing the bass (①–⑤). It then sends the processed audio from the DAC to a 1/4" jack for the active speaker (⑥).

Every part lists an **acceptable range** to use if you can't find the exact value. Capacitors are rated for voltage: anything rated 10 V or higher is fine here.

| Part | Value | Acceptable range | Status |
|---|---|---|---|
| Piezo pickup + input jack | $C_p$ measured 17.5–18 nF | any jack matching the pickup's plug | Required |
| Rs | 10 kΩ | 4.7–47 kΩ | Required (protection) |
| R1, R2 | 91 kΩ each (as built) | 10–470 kΩ, both the same value | Required |
| Rb | 510 kΩ (as built, for $C_p$ = 17.5–18 nF) | at least $8 / C_p$(nF) MΩ, up to 10 MΩ | Required |
| Cf | 10 µF electrolytic | 1–100 µF | Optional |
| Op-amp + A2→A3 jumper | on-chip | — | Required |
| Gain stage: Rg2, Rg1, Cg (replaces the jumper) | 47 kΩ, 10 kΩ, 10 µF electrolytic | Rg1 4.7–22 kΩ; Rg2 = Rg1 × (gain − 1); Cg ≥ 0.1 s ÷ Rg1 | Optional |
| Ra, Ca | 1 kΩ, 10 nF ceramic | Ra 470 Ω–2.2 kΩ; Ca chosen for a 10 kHz to (sample rate ÷ 2) cutoff | Optional |
| ADC | on-chip, pin A4 (A3 if Ra/Ca skipped) | — | Required |
| DAC | on-chip, pin A0 | — | Required |
| Ro, Cr | 1 kΩ, 10 nF ceramic | same as Ra, Ca | Optional |
| Co | 4.7 µF electrolytic | 2.2–47 µF | Required |
| Rp | 100 kΩ | 47 kΩ–1 MΩ | Optional |
| Output jack | 1/4" mono (TS) | a TRS jack works too, with the ring left unconnected | Required |

## Resistor color codes

All resistors in this build are 4-band, 5% tolerance (usually a tan body). Read the bands starting from the end where they're bunched together. The gold tolerance band sits slightly apart, at the other end. The order is: digit, digit, multiplier, tolerance (gold).

Values marked "as built" are the parts you have; the rest are design values.

| Part | Value | Bands |
|---|---|---|
| Rs | 10 kΩ (as built) | brown, black, orange, gold |
| R1, R2 | 91 kΩ (as built) | white, brown, orange, gold |
| Rb | 510 kΩ (as built) | green, brown, yellow, gold |
| Rg1 (optional) | 10 kΩ | brown, black, orange, gold |
| Rg2 (optional) | 47 kΩ | yellow, violet, orange, gold |
| Ra (optional) | 1 kΩ | brown, black, red, gold |
| Ro (optional) | 1 kΩ | brown, black, red, gold |
| Rp (optional) | 100 kΩ | brown, black, yellow, gold |

Rs and Rg1 are the same value (10 kΩ), and so are Ra and Ro (1 kΩ), so keep them labeled on the breadboard. If you're unsure, check with a multimeter's Ω setting; that's faster than squinting at bands.

## ① Piezo pickup and jack — required

The piezo crystal makes a small voltage when the string squeezes it. Electrically it behaves like a voltage source in series with a small capacitor, $C_p$ (typically 1–20 nF). On the jack, the tip carries the signal and the sleeve goes to Arduino GND.

Measure $C_p$ with a multimeter in capacitance mode across tip and sleeve, with the cable you'll actually use connected. That number determines Rb.

**As built:** $C_p$ measured **17.5–18 nF** across the pickups.

**Acceptable range:** any jack that fits the pickup's plug: 1/4" or 3.5 mm, mono (TS) or stereo (TRS). For a TRS jack, use tip and sleeve and leave the ring unconnected.

## ① Rs, 10 kΩ — required (protection)

A hard hit can make a piezo spike to several volts, beyond the 0–5 V a pin can take. The pin has tiny internal protection diodes that clamp those spikes, and Rs limits the current through them so they don't burn out.

Rs has no effect on the sound, because it's tiny compared to Rb and the op-amp input. The circuit would work without it, but it's the cheapest part on the board and protects the Arduino, so keep it.

**Acceptable range:** 4.7–47 kΩ. Lower values protect less; higher values add a little hiss. Anything in this range is still tiny next to Rb.

## ② R1 and R2, 91 kΩ each (as built) — required

The piezo swings above and below 0 V, but the ADC can only read 0–5 V. Anything below 0 V would be chopped off, which distorts every note.

Two equal resistors from 5 V to GND split the supply in half, making about 2.5 V at the point between them. This **bias** voltage becomes the center the audio wiggles around, so the whole wave fits in the ADC's window.

This doesn't halve the ADC's range. After you subtract the silence value in code, the downswing uses −8192 to 0 and the upswing uses 0 to +8191.

**Acceptable range:** 10–470 kΩ, and **R1 and R2 must be the same value** so the bias lands near 2.5 V. Below 10 kΩ wastes current. Above about 470 kΩ, the divider stops looking small next to Rb.

Small mismatches are fine. With 5% resistors the center might be 2.4 V instead of 2.5 V; measure the real silence value in code and subtract that instead of exactly 8192.

## ② Cf, 10 µF — optional

The intended job of Cf is to smooth noise on the 5 V rail out of the 2.5 V bias. In this circuit, Rb and the piezo's own $C_p$ already form a low-pass filter on that same path. Its cutoff is about 7 Hz with a 10 nF pickup and about 72 Hz with 1 nF, so power-bank switching noise (kHz) is already heavily cut.

There's also partial cancellation: by default the ADC measures against the same 5 V rail, so rail noise shifts the bias and the ADC's measuring scale together.

**Rule:** build without Cf. Add it if you hear steady hiss or whine when nothing is playing. It's an electrolytic capacitor, so it's polarized: the stripe (−) goes to GND.

**Acceptable range:** 1–100 µF, rated 10 V or higher. Bigger smooths more but takes longer to settle at power-on.

## ② Rb, 510 kΩ (as built) — required, and the key part for bass

Rb carries the 2.5 V bias to A1. Its size is what keeps the bass.

The piezo holds charge like a capacitor, and Rb is the path that charge drains through. Slow vibrations (low notes) give the charge time to leak away during each swing, which weakens the bass. A bigger Rb means a slower leak. The cutoff below which the signal fades is:

$$f_c = \frac{1}{2\pi \cdot R_b \cdot C_p}$$

| $C_p$ | Rb 2.2 MΩ | Rb 10 MΩ |
|---|---|---|
| 1 nF | 72 Hz (too high) | 16 Hz |
| 5 nF | 14 Hz | 3 Hz |
| 10 nF | 7 Hz | 1.6 Hz |

Aim for 20 Hz or lower; low E on a bass is 41 Hz.

Why not wire the R1/R2 midpoint straight to A1? The divider looks like about 45 kΩ to the piezo (91k‖91k). With your 17.5–18 nF pickups that puts the cutoff around 200 Hz, which removes every bass fundamental.

Rb doesn't change the bias voltage, because almost no current flows into the op-amp input, so almost no voltage is lost across Rb.

**Acceptable range:** at least the value below, up to 10 MΩ:

$$R_b \geq \frac{8}{C_p \text{ in nF}} \text{ MΩ}$$

That's the value that puts $f_c$ at 20 Hz. For example, a 5 nF pickup needs at least 1.6 MΩ, and a 1 nF pickup needs at least 8 MΩ. Above 10 MΩ the input starts picking up hum and leakage, so stay at 10 MΩ or below.

**As built:** $C_p$ measured 17.5–18 nF, so the minimum is 8 / 17.5 ≈ 0.46 MΩ (0.44 MΩ at 18 nF). The 510 kΩ part is above it:

$$f_c = \frac{1}{2\pi \cdot 510\text{ kΩ} \cdot (17.5\text{ to }18)\text{ nF}} \approx 17\text{–}18 \text{ Hz}$$

That's below the 20 Hz target. Counting the divider's 45.5 kΩ (91k‖91k) in series, it's about 16 Hz.

## ③ Op-amp follower: on-chip, A1/A2/A3 plus a jumper — required

Each ADC reading briefly connects a tiny capacitor inside the chip to the pin and pulls a little current to fill it. The piezo can't supply that current, so its voltage would dip with every reading and the constant drain would also undo Rb's work.

An op-amp drives its output up when **+** is above **−**, and down when **+** is below **−**. The jumper from A3 (output) to A2 (**−**) makes the output chase the **+** input until they match. That setup is called a **follower**: the output equals the input.

- The **+** input (A1) draws almost no current, so the piezo is undisturbed.
- The output (A3) is powered by the Arduino's 5 V supply, so it can feed the ADC without sagging.

Enable it in the sketch with `OPAMP.begin(OPAMP_SPEED_HIGHSPEED)`. If the jumper is missing or the op-amp isn't started, A3 won't follow A1.

**Acceptable range:** the jumper is just a wire. Any jumper or short solid wire works.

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

**Acceptable range:**
- **Rg1:** 4.7–22 kΩ.
- **Rg2:** whatever gives your gain, $R_{g2} = R_{g1} \times (\text{gain} - 1)$, rounded down to the nearest value you have.
- **Cg:** at least $0.1\text{ s} \div R_{g1}$. That's 10 µF or more with a 10 kΩ Rg1, and 22 µF or more with a 4.7 kΩ Rg1. Up to 100 µF is fine, rated 10 V or higher.

## ④ Ra and Ca, 1 kΩ + 10 nF — optional

**Anti-aliasing.** The ADC takes snapshots at a fixed sample rate. Any frequency above half that rate gets misread as a fake lower tone (aliasing), and software can't remove it afterward. Ra and Ca form a low-pass filter at about 16 kHz to block those frequencies.

**Reservoir.** Ca also gives the ADC a small charge reservoir for each snapshot.

**Why optional:** the op-amp output is already low-impedance, so the ADC reads it fine without help. A bass piezo also has little content high enough to alias at a typical audio sample rate.

**Rule:** start without them and read A3 directly. Add them if pick attacks or slaps produce metallic, out-of-tune artifacts. Once added, read A4 instead. If your sample rate ends up under about 32 kHz, lower the cutoff to below half the sample rate.

**Acceptable range:**
- **Ra:** 470 Ω–2.2 kΩ.
- **Ca:** whatever puts the cutoff $f = \frac{1}{2\pi R_a C_a}$ between 10 kHz and half your sample rate. With Ra = 1 kΩ that's 4.7–15 nF.

Ceramic codes: "472" = 4.7 nF, "103" = 10 nF, "153" = 15 nF.

**Firmware note:** the comments in `firmware/bass_fx/bass_fx.ino` assume A4. Use A3 if you skip Ra/Ca.

## ⑤ ADC: on-chip, read with `analogRead` — required

With `analogReadResolution(14)`, readings run from 0 to 16383, and silence sits near 8192 (the 2.5 V bias). Subtract the silence value in code so the audio is centered on zero.

Quick check after building:
1. The R1/R2 midpoint should read about 2.5 V on a multimeter.
2. A3 should also read about 2.5 V.
3. Printed readings should sit near 8192 at silence and swing around it when you play.

**Acceptable range:** none needed; it's inside the chip. The 14-bit setting is chosen in code.

## ⑥ Output stage — DAC to the 1/4" jack

The processed audio leaves the Arduino on the DAC (pin A0) and goes to a separately powered active speaker. In order along the signal path:

### DAC, pin A0 — required

With `analogWriteResolution(12)`, values run from 0 to 4095, and silence is 2048, which comes out as about 2.5 V. In code, add 2048 back to each processed sample before writing it.

**Acceptable range:** none needed; it's inside the chip.

### Ro and Cr, 1 kΩ + 10 nF — optional (reconstruction low-pass)

The DAC changes voltage in steps, once per sample, so the output is a staircase. The sharp corners of the steps add high-frequency whine that isn't in the music. Ro and Cr form a low-pass filter at about 16 kHz that rounds off the steps.

**Why optional:** at a high sample rate (40 kHz or more), most of that whine is above hearing range, and a bass-focused speaker may not reproduce it anyway.

**Rule:** start without them, wiring A0 straight to Co. Add them if you hear high-pitched whine or harshness. Keep the cutoff below half your sample rate.

**Acceptable range:** same as Ra/Ca. Ro 470 Ω–2.2 kΩ, and Cr chosen so $\frac{1}{2\pi R_o C_r}$ falls between 10 kHz and half the sample rate. Don't go above 2.2 kΩ: Ro and the speaker's input form a divider, and a bigger Ro loses volume.

### Co, 4.7 µF electrolytic — required (DC blocker)

Even at silence the DAC sits at 2.5 V. Sent straight to the speaker, that constant DC would cause a thump at plug-in and power-on, and some speaker inputs handle DC badly.

A capacitor blocks steady DC and passes audio. After Co, the audio is centered on 0 V, which is what a speaker input expects. It's the same "blocks DC, passes AC" idea as Cg.

Co and the speaker's input (typically 10 kΩ or more) form a high-pass filter at about 3 Hz or lower, so the full bass passes.

Polarity: **+ toward the DAC** (2.5 V side), and the **− stripe toward the jack** (0 V side).

**Acceptable range:** 2.2–47 µF, rated 10 V or higher. Bigger only lowers the cutoff further, which is harmless. Below 2.2 µF, a low-impedance speaker input could start trimming the lowest notes.

### Rp, 100 kΩ to GND — optional (anti-pop)

Rp sits on the jack side of Co. When nothing is plugged in, the jack side would otherwise float, and plugging in the cable then makes a pop. Rp holds it at 0 V so plugging in is quiet. It's large enough that it barely loads the signal.

**Rule:** add it if you hear a pop when plugging in.

**Acceptable range:** 47 kΩ–1 MΩ.

### Output jack, 1/4" — required

Tip carries the signal from Co (or from Rp's junction). Sleeve goes to Arduino GND.

**Acceptable range:** any 1/4" mono (TS) panel jack. A stereo (TRS) jack works too; use tip and sleeve and leave the ring unconnected.

**Level:** a full-scale DAC swing is about 1.75 V RMS, louder than typical consumer line level (about 0.3 V RMS). If the speaker distorts even with its volume low, scale the samples down in code.
