#pragma once

#include "esphome/core/helpers.h"
#include "sefr_component.h"

#ifdef USE_SELECT
#include "esphome/components/select/select.h"
#endif
#ifdef USE_BUTTON
#include "esphome/components/button/button.h"
#endif

namespace esphome::sefr {

#ifdef USE_SELECT
/// Chooses the class being taught. The first option stops teaching.
class TeachSelect : public select::Select, public Parented<SEFRComponent> {
 protected:
  void control(size_t index) override { this->parent_->teach(static_cast<int>(index) - 1); }
};
#endif

#ifdef USE_BUTTON
class ResetButton : public button::Button, public Parented<SEFRComponent> {
 protected:
  void press_action() override { this->parent_->reset(); }
};
#endif

}  // namespace esphome::sefr
