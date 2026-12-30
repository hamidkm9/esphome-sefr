# SEFR for ESPHome

An [ESPHome](https://esphome.io) external component that learns to recognise states from
sensor readings, on the device itself. You show it examples from Home Assistant ("this is
what washing looks like", "this is idle") and it starts reporting the state it sees. There
is no training on a computer and no model file to upload.

It uses [SEFR](https://arxiv.org/abs/2006.04620), a linear classifier that learns in a
single pass. It keeps a sum per class and input plus the range of each input, so learning
a reading costs a few additions and the model for 3 inputs and 3 classes takes 224 bytes.
On an ESP32-S3 the component adds about 2 KB of code.

## Quick start

```yaml
external_components:
  - source: github://hamidkm9/esphome-sefr
    components: [sefr]

sefr:
  inputs: [power, vibration]          # any sensors on the device
  classes: [idle, washing, spinning]

text_sensor:
  - platform: sefr
    prediction:
      name: Washer state

select:
  - platform: sefr
    teach:
      name: Teach washer state

button:
  - platform: sefr
    reset:
      name: Forget washer states
```

In Home Assistant, set "Teach washer state" to `washing` while the machine washes. Every
reading the component takes in the meantime is learned as `washing`. Do the same for the
other states, then set it back to `Off`. Once two classes have examples, "Washer state"
shows the predicted class at every update. If it gets something wrong, teach that state a
little more; the new readings are added to what it already knows.

[examples/washing-machine-plug.yaml](examples/washing-machine-plug.yaml) is a complete
configuration for a power-metering smart plug.
[examples/m5stick-s3-motion.yaml](examples/m5stick-s3-motion.yaml) teaches an M5StickS3
to tell lying flat, standing upright and shaking apart, using its motion sensor and its
own buttons, with no network at all.

## Choosing inputs

SEFR draws a straight boundary between classes, so it works best when each state shifts
the inputs in its own direction. A single instant reading is often too noisy for that. A
washing machine heats, tumbles and pauses within the same wash, so the example gives SEFR
the average, lowest and highest power of the last minute, made with ESPHome's own
`copy` sensors and filters. Inputs can have any units and scales, since SEFR rescales each
one by the range it has seen.

Teach each class with readings that really belong to it. A few minutes of each state at a
10 second interval is a reasonable start. Classes do not need the same number of samples.

## Configuration

### `sefr`

- `inputs` (required): list of sensor IDs, 1 to 64. Their current values are read at each
  update.
- `classes` (required): list of 2 to 32 unique class names.
- `update_interval` (default `10s`): how often to read the inputs, learn (while teaching)
  and publish the prediction. Use `never` to drive it yourself with
  `component.update`.
- `restore` (default `true`): save the model in flash and load it at boot.
- `id`: set one if you have more than one `sefr` component.

An update is skipped while any input has no value yet.

### Entities

All take the usual options for their entity type (`name`, `id`, `icon`, filters, and so on)
and a `sefr_id` when there is more than one `sefr` component.

- `text_sensor` with `prediction`: the predicted class name. It has no value until two
  classes have examples, and becomes an empty string after a reset.
- `select` with `teach`: the class being taught. The first option, `Off` by default (change
  it with `off_option`), stops teaching. It is always `Off` after a reboot.
- `sensor` with `samples`: how many readings the model has learned.
- `button` with `reset`: forget everything learned.

### Actions

```yaml
# Learn every reading as this class until stopped
- sefr.teach:
    id: washer        # optional with a single sefr component
    class: washing    # templatable
- sefr.stop_teaching: washer

# Learn the current reading once
- sefr.learn:
    class: idle

# Forget everything
- sefr.reset: washer
```

`sefr.learn` lets another sensor do the labelling. For example, a door contact can teach a
room sensor what "window open" looks like:

```yaml
binary_sensor:
  - platform: gpio
    pin: GPIO4
    id: window
    on_state:
      - sefr.learn:
          class: !lambda 'return x ? "open" : "closed";'
```

In lambdas, `id(washer).get_prediction()` returns the predicted class index (or -1),
`get_classes()` the class names, `get_teaching()` the class being taught (or -1) and
`get_samples()` the number of learned readings.

## Saving

With `restore: true` the whole model is saved as one preference value. It takes
4 × (2·K·N + 2·N + 2·K² + 4·K + 2) bytes for N inputs and K classes: 192 bytes for 2 inputs
and 3 classes, 520 for 8 and 4, 1800 for 16 and 8.

The ESP32 has plenty of room. Some platforms keep saved values in a small store, and the
component refuses a configuration that does not fit there instead of failing to save at run
time:

- ESP8266: 512 bytes in flash with `restore_from_flash: true`, 256 without, shared by all
  components. ESPHome adds up every component's values and reports if they do not fit.
- RP2040 and RP2350: 511 bytes.
- `host`: 255 bytes per value.

Learned readings are saved when a teaching session ends or moves to another class, and a
reset is written right away. A reboot in the middle of a teaching session loses that
session only. `sefr.learn` saves at ESPHome's normal flash write interval (one minute by
default). Writing once per session instead of once per reading keeps flash wear low, which
matters on the ESP8266.

The saved model is tied to its inputs and classes. If you change either, the old model is
ignored and learning starts from scratch.

## Tests

`tests/run_host_tests.sh` builds `tests/host.yaml` as a program for Linux or macOS with
ESPHome's `host` platform and runs it three times. A simulated washing machine cycles
through idle, washing and spinning with noisy power and vibration readings. The first run
teaches for 750 readings and checks the predictions on the next 750 (about 95% correct). The
second run must restore that model and predict as well without any teaching, and the third
checks that a reset was saved. Along the way it checks every action, the select and the
reset button.

```sh
pip install esphome
tests/run_host_tests.sh
```

`tests/esp32-s3.yaml` is a compile test for a real chip, with the Home Assistant API:

```sh
cd tests && esphome compile esp32-s3.yaml
```

The M5StickS3 example has been run on the device. With about 20 seconds of teaching per
state (38 to 47 readings each), it got flat, upright and shaking right in the check that
followed, also when the stick lay tilted 35 to 40 degrees instead of flat. The model came
back from flash after every restart and reflash.

## How it works

SEFR is one-vs-rest. For class c and input f it takes the average of f, rescaled to 0..1,
over the readings of class c (p) and over all other readings (n), and sets the weight to
(p − n) / (p + n). The threshold for class c sits between the weighted averages of the two
groups. Prediction is one dot product per class, and the class with the highest score wins.
Since learning only updates sums, counts and ranges, the weights are recomputed after every
new reading.

The component uses the [SEFR Arduino library](https://github.com/hamidkm9/SEFR-Arduino),
installed from the PlatformIO registry as `hamid9/SEFR`.

Keshavarz, Abadeh, Rawassizadeh. *SEFR: A Fast Linear-Time Classifier for Ultra-Low Power
Devices.* [arXiv:2006.04620](https://arxiv.org/abs/2006.04620)

## License

MIT, see [LICENSE](LICENSE). Firmware built with ESPHome also includes ESPHome's own code
under its licenses.
