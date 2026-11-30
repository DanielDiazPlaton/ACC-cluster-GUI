#pragma once
#include <cstdint>

enum class ACCState {
    OFF = 0,
    STANDBY = 1,
    ACTIVE= 2,
    FOLLOWING= 3,
    AEB= 4,
    FAULT= 5,
    BRAKING_ALERT
};

struct ClusterState {
    float speed_kmh{0.0f};          // Velocidad digital central
    float engine_rpm{0.0f};         // Tacómetro analógico externo (0 - 6 x1000)
    float coolant_temp{0.5f};       // 0.0 (C) a 1.0 (H)
    float fuel_level{0.8f};         // 0.0 (E) a 1.0 (F)
    uint32_t odo_km{487};           // Odómetro
    int distance_to_empty{295};     // Autonomía restante
    
    // Señales específicas de ACC
    ACCState acc_state{ACCState::STANDBY};
    float lead_car_distance_m{35.0f}; // Distancia al vehículo líder detectada
    bool lead_car_detected{true};     // Si el radar/LiDAR detecta auto adelante
    // Trama CAN 0x180
std::uint8_t set_speed_kmh{0};
std::uint8_t time_gap_level{1};
std::uint8_t motor_pwm_duty{0};
std::uint8_t warning_flags{0};
std::uint8_t alive_crc{0};

// Trama CAN 0x181
std::uint16_t lidar_dist_cm{0xFFFF};
std::uint16_t ultrasonic_dist_cm{0xFFFF};
std::int16_t rel_speed_cms{0};
std::uint8_t throttle_cmd_pct{0};
std::uint8_t brake_cmd_pct{0};
};
inline void apply_acc_status(
    ClusterState& state,
    std::uint8_t acc_state,
    std::uint8_t vehicle_speed_kmh,
    std::uint8_t set_speed_kmh,
    std::uint8_t target_distance_m,
    std::uint8_t time_gap_level,
    std::uint8_t motor_pwm_duty,
    std::uint8_t warning_flags,
    std::uint8_t alive_crc)
{
    state.acc_state = acc_state <= 5
        ? static_cast<ACCState>(acc_state)
        : ACCState::FAULT;

    state.speed_kmh = vehicle_speed_kmh;
    state.set_speed_kmh = set_speed_kmh;
    state.lead_car_distance_m = target_distance_m;
    state.time_gap_level = time_gap_level;
    state.motor_pwm_duty = motor_pwm_duty;
    state.warning_flags = warning_flags;
    state.lead_car_detected = (warning_flags & 0x01u) != 0u;
    state.alive_crc = alive_crc;
}