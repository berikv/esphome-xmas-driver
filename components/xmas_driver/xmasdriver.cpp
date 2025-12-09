#include "xmasdriver.h"

#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_random.h"
#include <cmath>

namespace esphome {
namespace xmasdriver {

static const char *const TAG = "xmasdriver";
static const ledc_mode_t PWM_MODE = LEDC_LOW_SPEED_MODE;
static const ledc_timer_t PWM_TIMER = LEDC_TIMER_0;
static const ledc_timer_bit_t PWM_RESOLUTION = LEDC_TIMER_12_BIT;
static const uint32_t PWM_FREQ_HZ = 100;
static const ledc_channel_t FORWARD_CHANNEL = LEDC_CHANNEL_0;
static const ledc_channel_t REVERSE_CHANNEL = LEDC_CHANNEL_1;

void XmasDriver::setup() {
  ESP_LOGCONFIG(TAG, "Setting up XmasDriver...");

  if (this->forward_pin_ == nullptr || this->reverse_pin_ == nullptr) {
    ESP_LOGE(TAG, "Forward/reverse pins are not configured.");
    return;
  }

  this->forward_pin_->setup();
  this->forward_pin_->pin_mode(gpio::FLAG_OUTPUT);
  this->reverse_pin_->setup();
  this->reverse_pin_->pin_mode(gpio::FLAG_OUTPUT);

  this->configure_pwm_channels_();

  this->initialized_ = true;
  this->apply_output_();
}

void XmasDriver::configure_pwm_channels_() {
  ledc_timer_config_t timer_conf = {};
  timer_conf.speed_mode = PWM_MODE;
  timer_conf.duty_resolution = PWM_RESOLUTION;
  timer_conf.timer_num = PWM_TIMER;
  timer_conf.freq_hz = PWM_FREQ_HZ;
  timer_conf.clk_cfg = LEDC_AUTO_CLK;

  esp_err_t err = ledc_timer_config(&timer_conf);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to configure LEDC timer: %s", esp_err_to_name(err));
  }

  ledc_channel_config_t forward_conf = {};
  forward_conf.gpio_num = static_cast<int>(this->forward_pin_num_);
  forward_conf.speed_mode = PWM_MODE;
  forward_conf.channel = FORWARD_CHANNEL;
  forward_conf.intr_type = LEDC_INTR_DISABLE;
  forward_conf.timer_sel = PWM_TIMER;
  forward_conf.duty = 0;
  forward_conf.hpoint = 0;

  err = ledc_channel_config(&forward_conf);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to configure forward channel: %s", esp_err_to_name(err));
  }

  ledc_channel_config_t reverse_conf = {};
  reverse_conf.gpio_num = static_cast<int>(this->reverse_pin_num_);
  reverse_conf.speed_mode = PWM_MODE;
  reverse_conf.channel = REVERSE_CHANNEL;
  reverse_conf.intr_type = LEDC_INTR_DISABLE;
  reverse_conf.timer_sel = PWM_TIMER;
  reverse_conf.duty = 0;
  reverse_conf.hpoint = 0;

  err = ledc_channel_config(&reverse_conf);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to configure reverse channel: %s", esp_err_to_name(err));
  }
}

void XmasDriver::set_state(float brightness) {
  this->brightness_ = brightness;
  this->apply_output_();
}

void XmasDriver::update_effects(bool loop, float loop_speed, bool shimmer, bool sparks,
                                float shimmer_intensity) {
  this->loop_ = loop;
  this->loop_speed_ = loop_speed;
  this->shimmer_ = shimmer;
  this->sparks_ = sparks;
  this->shimmer_intensity_ = shimmer_intensity;
  this->apply_output_();
}

void XmasDriver::loop() {
  if (!this->initialized_) {
    return;
  }

  uint32_t now = millis();
  float dt = 0.0f;
  if (this->last_update_ms_ != 0) {
    dt = (now - this->last_update_ms_) / 1000.0f;
  }
  this->last_update_ms_ = now;

  if (this->loop_) {
    this->apply_loop_output_(dt);
  } else if (this->shimmer_ || this->sparks_) {
    this->apply_output_(dt);
  }
}

void XmasDriver::apply_output_(float dt) {
  if (!this->initialized_) {
    return;
  }

  if (this->loop_) {
    this->apply_loop_output_(dt);
    return;
  }

  float shimmer_mult = this->compute_shimmer_mult_(dt);
  float base_level = clamp(this->brightness_, 0.0f, 1.0f) * shimmer_mult;
  float spark_mult = this->compute_spark_mult_(dt, base_level);
  float level = base_level * spark_mult;
  if (level > 1.0f) level = 1.0f;

  const uint32_t max_duty = (1UL << static_cast<uint32_t>(PWM_RESOLUTION)) - 1;
  uint32_t active_counts = static_cast<uint32_t>(level * static_cast<float>(max_duty));
  if (active_counts > max_duty) {
    active_counts = max_duty;
  }
  uint32_t fwd_counts = active_counts / 2;
  uint32_t rev_counts = active_counts - fwd_counts;  // carry remainder to reverse
  this->apply_pwm_counts_(fwd_counts, rev_counts);

  // ESP_LOGD(TAG,
  //          "Applied static brightness=%.3f shimmer=%.3f spark=%.3f fwd=%u rev=%u level=%.3f",
  //          this->brightness_, shimmer_mult, spark_mult, fwd_counts, rev_counts, level);
}

void XmasDriver::dump_config() {
  ESP_LOGCONFIG(TAG, "XmasDriver:");
  LOG_PIN("  Forward Pin: ", this->forward_pin_);
  LOG_PIN("  Reverse Pin: ", this->reverse_pin_);
  ESP_LOGCONFIG(TAG, "  Brightness supported; shimmer dims randomly; loop uses fade curves;");
  ESP_LOGCONFIG(TAG, "  Sparks briefly boost brightness with clustered probability.");
}

void XmasDriver::apply_loop_output_(float dt) {
  const uint32_t max_duty = (1UL << static_cast<uint32_t>(PWM_RESOLUTION)) - 1;

  float shimmer_mult = this->compute_shimmer_mult_(dt);
  float base_level = clamp(this->brightness_, 0.0f, 1.0f) * shimmer_mult;
  float spark_mult = this->compute_spark_mult_(dt, base_level);
  float base = base_level * spark_mult;
  if (base > 1.0f) base = 1.0f;

  float speed = this->loop_speed_;
  if (speed < 0.1) speed = 0.1;
  if (speed > 10) speed = 10;
  float omega = M_PI * speed;
  
  // Other loop modes, may add support later
  
  // auto wave = [](float x) {
  //   float s = std::sinf(x) + 1.0f;  // 0..2
  //   float sq = std::powf(s, 2); // 0..4
  //   return sq / 4;
  // };

  // auto wave = [](float x) {
  //   float s = 1.0f - std::powf(std::sinf(x / 2), 4);
  //   return s;
  // };

  auto wave = [](float x) {
    float s = std::powf(std::sinf(x / 2), 10);
    return s;
  };

  float t = millis() / 1000.0f;
  float fwd_level = wave(t * omega);
  float rev_level = wave(t * omega + M_PI);

  uint32_t fwd_counts = static_cast<uint32_t>(fwd_level * base * static_cast<float>(max_duty) / 2);
  uint32_t rev_counts = static_cast<uint32_t>(rev_level * base * static_cast<float>(max_duty) / 2);
  if (fwd_counts > max_duty) fwd_counts = max_duty;
  if (rev_counts > max_duty) rev_counts = max_duty;

  this->apply_pwm_counts_(fwd_counts, rev_counts);
}

void XmasDriver::apply_pwm_counts_(uint32_t fwd_counts, uint32_t rev_counts) {
  const uint32_t max_duty = (1UL << static_cast<uint32_t>(PWM_RESOLUTION)) - 1;

  uint32_t deadband = (fwd_counts > 0 && rev_counts > 0) ? 1 : 0;
  if (fwd_counts > max_duty) fwd_counts = max_duty;
  if (rev_counts > max_duty) rev_counts = max_duty;
  uint32_t rev_hpoint = fwd_counts + deadband;
  if (rev_hpoint > max_duty) {
    rev_hpoint = max_duty;
  }
  if (rev_hpoint + rev_counts > max_duty) {
    rev_counts = (rev_hpoint >= max_duty) ? 0 : (max_duty - rev_hpoint);
  }

  esp_err_t err = ledc_set_duty_with_hpoint(PWM_MODE, FORWARD_CHANNEL, fwd_counts, 0);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to set forward duty: %s", esp_err_to_name(err));
  } else {
    ledc_update_duty(PWM_MODE, FORWARD_CHANNEL);
  }

  err = ledc_set_duty_with_hpoint(PWM_MODE, REVERSE_CHANNEL, rev_counts, rev_hpoint);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to set reverse duty: %s", esp_err_to_name(err));
  } else {
    ledc_update_duty(PWM_MODE, REVERSE_CHANNEL);
  }

  ESP_LOGV(TAG, "PWM fwd=%u rev=%u h_rev=%u", fwd_counts, rev_counts, rev_hpoint);
}

float XmasDriver::compute_shimmer_mult_(float dt) {
  float effective_dt = dt > 0.0f ? dt : (1.0f / this->target_speed_);
  float shimmer_mult = 1.0f;
  if (this->shimmer_) {
    this->shimmer_phase_ += effective_dt / this->shimmer_period_;
    if (this->shimmer_phase_ >= 1.0f) {
      this->shimmer_phase_ -= std::floor(this->shimmer_phase_);
      this->shimmer_period_ = this->clampf_(this->rand_normal_(1.0f, 0.2f), 0.5f, 1.5f);
      float intensity = this->clampf_(this->shimmer_intensity_, 0.0f, 10.0f);
      float amp = this->rand_normal_(0.25f, 0.16f) * intensity;
      this->shimmer_amp_ = this->clampf_(amp, 0.0f, 1.0f);
    }
    float wobble = 0.5f * (1.0f - std::cosf(2.0f * static_cast<float>(M_PI) * this->shimmer_phase_));
    shimmer_mult = this->clampf_(1.0f - this->shimmer_amp_ * wobble, 0.1f, 1.0f);
  } else {
    this->shimmer_phase_ = 0.0f;
    this->shimmer_amp_ = 0.05f;
    this->shimmer_period_ = 1.0f;
    shimmer_mult = 1.0f;
  }
  return shimmer_mult;
}

float XmasDriver::compute_spark_mult_(float dt, float base_level) {
  float effective_dt = dt > 0.0f ? dt : (1.0f / this->target_speed_);
  // Decay excitation over time to cluster sparks after a recent one.
  const float excitation_tau = 1.5f;
  this->spark_excitation_ *= std::exp(-effective_dt / excitation_tau);
  float rate = 0.2f * (1.0f + this->spark_excitation_);  // baseline ~ every 5s

  // Update spark elapsed timer.
  if (this->spark_elapsed_ <= this->spark_window_) {
    this->spark_elapsed_ += effective_dt;
  }

  // Decide if a new spark should start (only if brightness > 0).
  if (this->sparks_ && base_level > 0.0f && this->spark_elapsed_ > this->spark_window_) {
    float p = 1.0f - std::exp(-rate * effective_dt);
    float r = static_cast<float>(esp_random()) / static_cast<float>(UINT32_MAX);
    if (r < p) {
      this->spark_elapsed_ = 0.0f;
      this->spark_excitation_ = this->clampf_(this->spark_excitation_ + 1.0f, 0.0f, 6.0f);
    }
  }

  if (this->spark_elapsed_ > this->spark_window_) {
    return 1.0f;
  }

  float spark_duration = 0.05;
  float spark_multiplier =  4.0;
  float t = this->spark_elapsed_;
  if (t <= spark_duration) {
    return spark_multiplier;
  }
  if (t >= this->spark_window_) {
    return 1.0f;
  }
  float remaining = (this->spark_window_ - t) / (this->spark_window_ - spark_duration);  // 0..1
  float mult = 1.0f + (spark_multiplier - 1.0f) * remaining;
  return mult;
}

float XmasDriver::rand_normal_(float mean, float stddev) {
  // Box-Muller transform using esp_random().
  float u1 = (static_cast<float>(esp_random()) + 1.0f) / (static_cast<float>(UINT32_MAX) + 2.0f);
  float u2 = (static_cast<float>(esp_random()) + 1.0f) / (static_cast<float>(UINT32_MAX) + 2.0f);
  float mag = std::sqrtf(-2.0f * std::logf(u1));
  float z0 = mag * std::cosf(2.0f * static_cast<float>(M_PI) * u2);
  return mean + stddev * z0;
}

}  // namespace xmasdriver
}  // namespace esphome
