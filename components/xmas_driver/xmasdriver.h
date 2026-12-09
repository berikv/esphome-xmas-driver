#pragma once

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include <cmath>

namespace esphome {
namespace xmasdriver {

class XmasDriver : public Component {
 public:
  void set_forward_pin(GPIOPin *pin) { forward_pin_ = pin; }
  void set_reverse_pin(GPIOPin *pin) { reverse_pin_ = pin; }
  void set_forward_pin_number(uint8_t pin) { forward_pin_num_ = pin; }
  void set_reverse_pin_number(uint8_t pin) { reverse_pin_num_ = pin; }

  void set_state(float brightness);
  void update_effects(bool loop, float loop_speed, bool shimmer, bool sparks,
                      float shimmer_intensity);

  void setup() override;
  void dump_config() override;
  void loop() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }

 protected:
  void apply_output_(float dt = 0.0f);
  void apply_loop_output_(float dt);
  void apply_pwm_counts_(uint32_t fwd_counts, uint32_t rev_counts);
  float compute_shimmer_mult_(float dt);
  float compute_spark_mult_(float dt, float base_level);
  float clampf_(float v, float lo, float hi) { return std::fmax(lo, std::fmin(hi, v)); }
  float rand_normal_(float mean, float stddev);
  void configure_pwm_channels_();

  GPIOPin *forward_pin_{nullptr};
  GPIOPin *reverse_pin_{nullptr};
  uint8_t forward_pin_num_{0};
  uint8_t reverse_pin_num_{0};

  float brightness_{1.0f};
  bool loop_{false};
  float loop_speed_{0.4};
  bool shimmer_{false};
  float shimmer_intensity_{1.0f};
  bool sparks_{false};
  bool initialized_{false};
  uint32_t last_update_ms_{0};
  float shimmer_phase_{0.0f};
  float shimmer_amp_{0.05f};
  float shimmer_period_{1.0f};
  float spark_excitation_{0.0f};
  float spark_elapsed_{1.0f};  // seconds since spark start; >spark_window means inactive
  const float spark_window_{0.2f};
  const float target_speed_{60.0f};  // nominal loop rate when dt is 0
};

}  // namespace xmasdriver
}  // namespace esphome
