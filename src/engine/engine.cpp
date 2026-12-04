#include "engine.hpp"

#include <algorithm>
#include <tuple>

#include "io/sd_card.hpp"
#include "io/serializable.hpp"
#include "patchable.hpp"

namespace sndbx {

// helpers
namespace {

template <typename Container>
ModuleConnection *
find_connection(Container &c, ModulePosition src_pos, std::uint8_t output_idx,
                ModulePosition dst_pos, std::uint8_t input_idx) {
	return std::find_if(
	    c.begin(), c.end(),
	    [src_pos, output_idx, dst_pos, input_idx](const auto &c) {
		    return src_pos == c.src_pos && output_idx == c.output_idx &&
		           dst_pos == c.dst_pos && input_idx == c.input_idx;
	    });
}

template <typename Container>
const ModuleConnection *
find_connection(const Container &c, ModulePosition src_pos,
                std::uint8_t output_idx, ModulePosition dst_pos,
                std::uint8_t input_idx) {
	return std::find_if(
	    c.cbegin(), c.cend(),
	    [src_pos, output_idx, dst_pos, input_idx](const auto &c) {
		    return src_pos == c.src_pos && output_idx == c.output_idx &&
		           dst_pos == c.dst_pos && input_idx == c.input_idx;
	    });
}

} // namespace

namespace audio {
bool connect(const Patchable &src, std::uint8_t output_idx,
             const Patchable &dst, std::uint8_t input_idx, AudioGraph &graph) {
	assert(output_idx < src.num_outs() && input_idx < dst.num_ins());

	const auto [out_id, out_port] =
	    src.patch_point(ModulePort{PortType::OUT, output_idx});
	const auto [in_id, in_port] =
	    dst.patch_point(ModulePort{PortType::IN, input_idx});

	assert(out_id && in_id);
	return graph.connect(out_id, out_port, in_id, in_port);
}

bool disconnect(const Patchable &src, std::uint8_t output_idx,
                const Patchable &dst, std::uint8_t input_idx,
                AudioGraph &graph) {
	assert(output_idx < src.num_outs() && input_idx < dst.num_ins());

	const auto [out_id, out_port] =
	    src.patch_point({PortType::OUT, output_idx});
	const auto [in_id, in_port] = dst.patch_point({PortType::IN, input_idx});

	assert(out_id && in_id);
	return graph.disconnect(out_id, out_port, in_id, in_port);
}
} // namespace audio

bool Engine::has_module(ModulePosition pos) {
	return module_map_.is_occupied(pos);
}

auto Engine::create_module(ModuleType type, ModulePosition pos)
    -> nst::expected<ModuleView, Error> {
	if (module_map_.is_full()) {
		return Error::CAPACITY_REACHED;
	}

	if (module_map_.is_occupied(pos)) {
		return Error::LOCATION_OCCUPIED;
	}

	if (!create_module_impl(type, pos, ModuleTypes::index_sequence{})) {
		return Error::MODULE_POOL_EXHAUSTED;
	}
	// link to audio graph if module is Patchable, delete module if failure
	auto &new_module = module_map_[pos];
	if (new_module.holds<Patchable>() &&
	    !new_module.get<Patchable>().link(audio_graph_)) {
		delete_module(pos);
		return Error::MODULE_AUDIO_FAILED;
	}
	return new_module;
}

void Engine::delete_module(ModulePosition pos) {
	module_map_.remove(pos, module_pools::release);
	// remove all associated connections
	connections_.erase(std::remove_if(connections_.begin(), connections_.end(),
	                                  [pos](const auto &c) {
		                                  return c.src_pos == pos ||
		                                         c.dst_pos == pos;
	                                  }),
	                   connections_.end());
}

bool Engine::connect(ModulePosition src_pos, std::uint8_t output_idx,
                     ModulePosition dst_pos, std::uint8_t input_idx) {
	Serial.printf("connecting %d output %d to %d input %d\n", src_pos.value,
	              output_idx, dst_pos.value, input_idx);
	assert(module_map_.is_occupied(src_pos) &&
	       module_map_.is_occupied(dst_pos));

	if (src_pos == dst_pos) {
		return false;
	}

	if (connections_.is_full()) {
		return false;
	}

	if (connection_exists(src_pos, output_idx, dst_pos, input_idx)) {
		return false;
	}

	const auto &src = module_map_[src_pos];
	const auto &dst = module_map_[dst_pos];
	if (!src.holds<Patchable>() || !dst.holds<Patchable>()) {
		return false;
	}

	return audio::connect(src.get<Patchable>(), output_idx,
	                      dst.get<Patchable>(), input_idx, audio_graph_) &&
	       connections_.emplace_back(
	           ModuleConnection{src_pos, output_idx, dst_pos, input_idx});
}

bool Engine::disconnect(ModulePosition src_pos, std::uint8_t output_idx,
                        ModulePosition dst_pos, std::uint8_t input_idx) {
	auto it =
	    find_connection(connections_, src_pos, output_idx, dst_pos, input_idx);
	if (it == connections_.end()) {
		return false;
	}

	const auto &src = module_map_[src_pos];
	const auto &dst = module_map_[dst_pos];
	if (!src.holds<Patchable>() || !dst.holds<Patchable>()) {
		return false;
	}

	if (!audio::disconnect(src.get<Patchable>(), output_idx,
	                       dst.get<Patchable>(), input_idx, audio_graph_)) {
		return false;
	}
	connections_.erase(it);
	return true;
}

namespace {
static std::array<bool, limits::max_in_ports> avail_ins;
static std::array<bool, limits::max_out_ports> avail_outs;
} // namespace

bool Engine::connect_first(ModulePosition src_pos, ModulePosition dst_pos) {
	assert(module_map_.is_occupied(src_pos) &&
	       module_map_.is_occupied(dst_pos));

	const auto &src = module_map_[src_pos];
	const auto &dst = module_map_[dst_pos];
	if (!src.holds<Patchable>() || !dst.holds<Patchable>()) {
		return false;
	}

	const auto num_outs = src.get<Patchable>().num_outs();
	const auto num_ins = dst.get<Patchable>().num_ins();

	avail_ins.fill(true);
	avail_outs.fill(true);

	for (const auto &c : connections_) {
		if (c.src_pos == src_pos) {
			avail_outs[c.output_idx] = false;
		} else if (c.dst_pos == dst_pos) {
			avail_ins[c.input_idx] = false;
		}
	}

	auto first_true_idx = [](const auto &ports) -> std::uint8_t {
		for (std::size_t i{}; i < ports.size(); ++i) {
			if (ports[i]) {
				return i;
			}
		}
		return ports.size();
	};

	const auto first_output = first_true_idx(avail_outs);
	if (first_output >= num_outs) {
		return false;
	}
	const auto first_input = first_true_idx(avail_ins);
	if (first_input >= num_ins) {
		return false;
	}

	return connect(src_pos, first_output, dst_pos, first_input);
}

bool Engine::disconnect_first(ModulePosition src_pos, ModulePosition dst_pos) {
	for (const auto &c : connections_) {
		if (c.src_pos == src_pos && c.dst_pos == dst_pos) {
			return disconnect(src_pos, c.output_idx, dst_pos, c.input_idx);
		}
	}
	return false;
}

bool Engine::connection_exists(ModulePosition src_pos,
                               ModulePosition dst_pos) const {
	for (const auto &c : connections_) {
		if (src_pos == c.src_pos && dst_pos == c.dst_pos) {
			return true;
		}
	}
	return false;
}

bool Engine::connection_exists(ModulePosition src_pos, std::uint8_t output_idx,
                               ModulePosition dst_pos,
                               std::uint8_t input_idx) const {
	for (const auto &c : connections_) {
		if (src_pos == c.src_pos && dst_pos == c.dst_pos &&
		    c.input_idx == input_idx && c.output_idx == output_idx) {
			return true;
		}
	}
	return false;
}

bool Engine::save_patch(std::string_view name) {
	auto patch_file = SD.open(name.data(), FILE_WRITE);
	if (!patch_file) {
		return false;
	}

	SerializationBuffer buffer{};

	patch_file.println("modules:");
	for (std::size_t i{}; i < limits::grid_size; ++i) {
		const auto pos = ModulePosition{i};
		if (!module_map_.is_occupied(pos)) {
			continue;
		}

		nst::invoke_if<Serializable>(
		    module_map_[pos],
		    [&buffer](const auto &module) { module.serialize(buffer); });
		patch_file.print('\n');
	}

	patch_file.println("connections:");

	for (const auto &c : connections_) {
		buffer.write((std::byte)c.src_pos.value);
		buffer.write((std::byte)c.dst_pos.value);
		buffer.write((std::byte)c.input_idx);
		buffer.write((std::byte)c.output_idx);
	}

	patch_file.write(buffer.data(), buffer.size());
	return true;
}

bool Engine::is_input_open(ModulePosition pos, std::uint8_t input_idx) {
	const auto &module = module_map_[pos];
	if (!module.holds<Patchable>()) {
		return false;
	}

	if (input_idx >= module.get<Patchable>().num_ins()) {
		return false;
	}

	for (const auto &c : connections_) {
		if (c.dst_pos == pos && c.input_idx == input_idx) {
			return false;
		}
	}
	return true;
}

bool Engine::is_output_open(ModulePosition pos, std::uint8_t output_idx) {
	const auto &module = module_map_[pos];
	if (!module.holds<Patchable>()) {
		return false;
	}

	if (output_idx >= module.get<Patchable>().num_outs()) {
		return false;
	}

	for (const auto &c : connections_) {
		if (c.src_pos == pos && c.output_idx == output_idx) {
			return false;
		}
	}
	return true;
}

} // namespace sndbx