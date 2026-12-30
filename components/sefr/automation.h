#pragma once

#include <string>

#include "esphome/core/automation.h"
#include "esphome/core/helpers.h"
#include "sefr_component.h"

namespace esphome::sefr {

template<typename... Ts> class LearnAction final : public Action<Ts...>, public Parented<SEFRComponent> {
 public:
  TEMPLATABLE_VALUE(std::string, class_name)

  void play(const Ts &...x) override { this->parent_->learn(this->parent_->class_index(this->class_name_.value(x...))); }
};

template<typename... Ts> class TeachAction final : public Action<Ts...>, public Parented<SEFRComponent> {
 public:
  TEMPLATABLE_VALUE(std::string, class_name)

  void play(const Ts &...x) override { this->parent_->teach(this->parent_->class_index(this->class_name_.value(x...))); }
};

template<typename... Ts> class StopTeachingAction final : public Action<Ts...>, public Parented<SEFRComponent> {
 public:
  void play(const Ts &...x) override { this->parent_->stop_teaching(); }
};

template<typename... Ts> class ResetAction final : public Action<Ts...>, public Parented<SEFRComponent> {
 public:
  void play(const Ts &...x) override { this->parent_->reset(); }
};

}  // namespace esphome::sefr
