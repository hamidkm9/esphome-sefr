#pragma once

#include <string>
#include <vector>

#include <SEFR.h>

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"

#ifdef USE_TEXT_SENSOR
#include "esphome/components/text_sensor/text_sensor.h"
#endif
#ifdef USE_SELECT
#include "esphome/components/select/select.h"
#endif

namespace esphome::sefr {

/// Reads a set of sensors, learns labelled readings with SEFR and publishes the predicted class.
///
/// The model lives in the templated SEFRModel below, sized at compile time from the number of
/// inputs and classes; everything that does not depend on those sizes is here.
class SEFRComponent : public PollingComponent {
 public:
  void add_input(sensor::Sensor *input) { this->inputs_.push_back(input); }
  void add_class(const std::string &name) { this->classes_.push_back(name); }
  void set_restore(bool restore) { this->restore_ = restore; }
  void set_preference_key(const std::string &key) { this->preference_key_ = key; }
#ifdef USE_TEXT_SENSOR
  void set_prediction_text_sensor(text_sensor::TextSensor *sensor) { this->prediction_sensor_ = sensor; }
#endif
  void set_samples_sensor(sensor::Sensor *sensor) { this->samples_sensor_ = sensor; }
#ifdef USE_SELECT
  void set_teach_select(select::Select *teach_select) { this->teach_select_ = teach_select; }
#endif

  void setup() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  /// Learn every reading as class `label` until stop_teaching() is called.
  void teach(int label);
  void stop_teaching() { this->teach(-1); }
  /// Learn the current reading once as class `label`. Returns false if a reading is missing.
  bool learn(int label);
  /// Forget everything learned so far, also in flash.
  void reset();

  /// Index of a class name, or -1 if there is no such class.
  int class_index(const std::string &name) const;
  const std::vector<std::string> &get_classes() const { return this->classes_; }
  int get_teaching() const { return this->teaching_; }
  /// The last predicted class index, or -1 before the model is trained.
  int get_prediction() const { return this->prediction_; }
  uint32_t get_samples() const;

 protected:
  /// Read all inputs into features_. Returns false if any input has no valid state.
  bool read_inputs_();
  void persist_now_();
  void publish_samples_();
  void publish_teaching_();

  // The sized model, implemented by SEFRModel
  virtual bool model_learn_(const float *features, uint16_t label) = 0;
  virtual bool model_train_() = 0;
  virtual uint16_t model_predict_(const float *features) const = 0;
  virtual bool model_trained_() const = 0;
  virtual uint32_t model_count_(uint16_t label) const = 0;
  virtual void model_reset_() = 0;
  virtual void model_save_() = 0;
  virtual bool model_load_() = 0;

  std::vector<sensor::Sensor *> inputs_;
  std::vector<std::string> classes_;
  std::vector<float> features_;
  std::string preference_key_;
  int teaching_{-1};
  int prediction_{-1};
  bool restore_{true};
#ifdef USE_TEXT_SENSOR
  text_sensor::TextSensor *prediction_sensor_{nullptr};
#endif
  sensor::Sensor *samples_sensor_{nullptr};
#ifdef USE_SELECT
  select::Select *teach_select_{nullptr};
#endif
};

template<uint16_t N_FEATURES, uint16_t N_CLASSES> class SEFRModel : public SEFRComponent {
  // model_bytes() in __init__.py reserves this much preference space on the ESP8266
  static_assert(sizeof(::SEFR<N_FEATURES, N_CLASSES>) ==
                    4 * (2 * N_CLASSES * N_FEATURES + 2 * N_FEATURES + 2 * N_CLASSES * N_CLASSES + 4 * N_CLASSES + 2),
                "SEFR's layout changed: update model_bytes() in __init__.py");

 protected:
  bool model_learn_(const float *features, uint16_t label) override {
    return this->model_.learn(features, label);
  }
  bool model_train_() override { return this->model_.train(); }
  uint16_t model_predict_(const float *features) const override { return this->model_.predict(features); }
  bool model_trained_() const override { return this->model_.isTrained(); }
  uint32_t model_count_(uint16_t label) const override { return this->model_.count(label); }
  void model_reset_() override { this->model_.reset(); }

  // SEFR holds only arrays of numbers, so the whole object, training sums included, can be
  // stored byte for byte. The key covers the sizes, the class names and the library version,
  // so a stored model with a different layout or meaning is never loaded.
  void model_save_() override {
    if (this->restore_)
      this->pref_.save(&this->model_);
  }
  bool model_load_() override {
    this->pref_ = global_preferences->make_preference<::SEFR<N_FEATURES, N_CLASSES>>(
        fnv1_hash(this->preference_key_ + ":" SEFR_VERSION), true);
    return this->pref_.load(&this->model_);
  }

  ::SEFR<N_FEATURES, N_CLASSES> model_;
  ESPPreferenceObject pref_;
};

}  // namespace esphome::sefr
