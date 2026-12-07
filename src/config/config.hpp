#ifndef SANDBOX_CONFIG_HPP_
#define SANDBOX_CONFIG_HPP_

#include <cstdint>

namespace sndbx::limits {

inline constexpr auto max_audio_graph_nodes = 128U;
inline constexpr auto max_audio_graph_patches = 128U;
inline constexpr auto max_modules = 64U;
inline constexpr auto max_module_connections = 128U;
inline constexpr auto max_in_ports = 8U;
inline constexpr auto max_out_ports = 8U;
inline constexpr auto max_module_ctrls = 4U;
inline constexpr auto max_ctrl_name_len = 8U;
inline constexpr auto max_port_name_len = 3U;
inline constexpr auto max_steps_per_sequencer = 32U;

inline constexpr auto max_file_line_len = 64U;
inline constexpr auto max_files_in_directory = 128U;
inline constexpr auto max_filename_len = 32U;
inline constexpr auto max_module_name_len = 13U;
inline constexpr auto max_module_desc_len = 72U;

inline constexpr auto max_input_evts = 32U;
inline constexpr auto screen_width_px = std::uint16_t{320};
inline constexpr auto screen_height_px = std::uint16_t{240};

inline constexpr auto serialization_buffer_max = 256U;

inline constexpr auto grid_rows = 8U;
inline constexpr auto grid_cols = 8U;
inline constexpr auto grid_size = grid_rows * grid_cols;

inline constexpr auto max_audio_blocks = 256U;

} // namespace sndbx::limits

namespace sndbx::config {

constexpr auto trellis_rows = 2U;
constexpr auto trellis_cols = 2U;
constexpr auto num_encoders = 4U;
constexpr auto num_buttons = 4U;
constexpr auto bank_start_idx = 56U;
constexpr auto led_brightness = 0.7f;
constexpr auto screen_brightness = 0.7f;

constexpr auto mode_button_num = 0;
constexpr auto save_button_num = 1;
constexpr auto load_button_num = 2;
constexpr auto shift_button_num = 3;

} // namespace sndbx::config

#endif