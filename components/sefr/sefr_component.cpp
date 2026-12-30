#include "sefr_component.h"

#include <cmath>

#include "esphome/core/log.h"

namespace esphome::sefr {

static const char *const TAG = "sefr";

void SEFRComponent::setup() {
  this->features_.resize(this->inputs_.size());
  if (this->restore_ && this->model_load_()) {
    ESP_LOGI(TAG, "Restored a model with %" PRIu32 " samples", this->get_samples());
  }
  this->publish_samples_();
  this->publish_teaching_();
}

void SEFRComponent::dump_config() {
  ESP_LOGCONFIG(TAG,
                "SEFR classifier:\n"
                "  Inputs: %u\n"
                "  Classes: %u\n"
                "  Restore: %s\n"
                "  Samples learned: %" PRIu32,
                static_cast<unsigned>(this->inputs_.size()), static_cast<unsigned>(this->classes_.size()),
                YESNO(this->restore_), this->get_samples());
  for (size_t i = 0; i < this->classes_.size(); i++) {
    ESP_LOGCONFIG(TAG, "    %s: %" PRIu32 " samples", this->classes_[i].c_str(),
                  this->model_count_(static_cast<uint16_t>(i)));
  }
  LOG_UPDATE_INTERVAL(this);
}

bool SEFRComponent::read_inputs_() {
  for (size_t i = 0; i < this->inputs_.size(); i++) {
    const float value = this->inputs_[i]->get_state();
    if (std::isnan(value))
      return false;
    this->features_[i] = value;
  }
  return true;
}

void SEFRComponent::update() {
  if (!this->read_inputs_()) {
    ESP_LOGV(TAG, "Skipping update: an input has no value yet");
    return;
  }
  if (this->teaching_ >= 0 && this->model_learn_(this->features_.data(), static_cast<uint16_t>(this->teaching_))) {
    // Training is one pass over the per-class sums, cheap enough to redo after every sample.
    // The model is saved when the teaching session ends, see teach().
    this->model_train_();
    this->publish_samples_();
  }
  if (!this->model_trained_())
    return;

  const int prediction = this->model_predict_(this->features_.data());
  this->prediction_ = prediction;
#ifdef USE_TEXT_SENSOR
  if (this->prediction_sensor_ != nullptr)
    this->prediction_sensor_->publish_state(this->classes_[prediction]);
#endif
}

void SEFRComponent::teach(int label) {
  if (label >= static_cast<int>(this->classes_.size()))
    label = -1;
  const int previous = this->teaching_;
  this->teaching_ = label;
  if (previous >= 0) {
    // Saving once per teaching session instead of once per sample spares the flash; a reboot
    // in the middle of a session loses only that session
    this->model_save_();
  }
  if (label >= 0) {
    ESP_LOGI(TAG, "Teaching class '%s'", this->classes_[label].c_str());
  } else if (previous >= 0) {
    ESP_LOGI(TAG, "Stopped teaching, %" PRIu32 " samples learned", this->get_samples());
    this->persist_now_();
  }
  this->publish_teaching_();
}

bool SEFRComponent::learn(int label) {
  if (label < 0 || label >= static_cast<int>(this->classes_.size()) || !this->read_inputs_())
    return false;
  if (!this->model_learn_(this->features_.data(), static_cast<uint16_t>(label)))
    return false;
  this->model_train_();
  // Written at ESPHome's normal flash write interval
  this->model_save_();
  this->publish_samples_();
  return true;
}

void SEFRComponent::reset() {
  this->model_reset_();
  this->model_save_();
  this->persist_now_();
  this->prediction_ = -1;
#ifdef USE_TEXT_SENSOR
  // Text sensors have no unknown state; an empty prediction until two classes are taught again
  if (this->prediction_sensor_ != nullptr && this->prediction_sensor_->has_state())
    this->prediction_sensor_->publish_state("");
#endif
  ESP_LOGI(TAG, "Model reset");
  this->publish_samples_();
}

void SEFRComponent::persist_now_() {
  // The end of a teaching session and a reset are rare, explicit actions, so they are written
  // right away rather than at the next flash write interval
  if (this->restore_)
    global_preferences->sync();
}

void SEFRComponent::publish_samples_() {
  if (this->samples_sensor_ != nullptr)
    this->samples_sensor_->publish_state(this->get_samples());
}

void SEFRComponent::publish_teaching_() {
#ifdef USE_SELECT
  if (this->teach_select_ != nullptr)
    this->teach_select_->publish_state(static_cast<size_t>(this->teaching_ + 1));
#endif
}

int SEFRComponent::class_index(const std::string &name) const {
  for (size_t i = 0; i < this->classes_.size(); i++) {
    if (this->classes_[i] == name)
      return static_cast<int>(i);
  }
  return -1;
}

uint32_t SEFRComponent::get_samples() const {
  uint32_t total = 0;
  for (size_t i = 0; i < this->classes_.size(); i++)
    total += this->model_count_(static_cast<uint16_t>(i));
  return total;
}

}  // namespace esphome::sefr
