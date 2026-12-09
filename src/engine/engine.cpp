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

const ModuleView &Engine::get_module(ModulePosition pos) const {
	return module_map_[pos];
}

ModuleView &Engine::get_module(ModulePosition pos) { return module_map_[pos]; }

bool Engine::has_module(ModulePosition pos) {
	return module_map_.is_occupied(pos);
}

ModuleType Engine::get_module_type(ModulePosition pos) const {
	return module_map_.get_module_type(pos);
}

auto Engine::create_module(ModuleType type, ModulePosition pos)
    -> nst::expected<ModuleView, Error> {
	if (module_map_.is_full()) {
		return Error::CAPACITY_REACHED;
	}

	if (module_map_.is_occupied(pos)) {
		return Error::LOCATION_OCCUPIED;
	}

	switch (type.value) {
	case module_type<Sequencer>.value: {
		auto seq = create_module<Sequencer>(pos);
		if (!seq) {
			return Error::MODULE_POOL_EXHAUSTED;
		}
		sequencer_data_.emplace_back(seq, pos);
		break;
	}
	default: {
		if (!create_module_impl(type, pos, ModuleTypes::index_sequence{})) {
			return Error::MODULE_POOL_EXHAUSTED;
		}
		break;
	}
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
	// remove the module's devices from the audio graph
	if (auto m = get_module(pos).get_if<Patchable>()) {
		m->unlink(audio_graph_);
	}

	const auto type = module_map_.get_module_type(pos);
	if (type == module_type<Sequencer>) {
		// delete child steps and update bookkeeping
		auto it = std::find_if(
		    sequencer_data_.begin(), sequencer_data_.end(),
		    [pos](const auto &data) { return data.parent_pos == pos; });
		assert(it != sequencer_data_.end());

		for (const auto [_, pos] : it->steps) {
			module_map_.remove(pos, module_pools::release);
		}
		sequencer_data_.erase(it);
	}
	if (type == module_type<Keyboard>) {
		// delete child keys and update bookkeeping
		auto it = std::find_if(
		    keyboard_data_.begin(), keyboard_data_.end(),
		    [pos](const auto &data) { return data.parent_pos == pos; });
		assert(it != keyboard_data_.end());

		for (const auto [_, pos] : it->keys) {
			module_map_.remove(pos, module_pools::release);
		}
		keyboard_data_.erase(it);
	}

	module_map_.remove(pos, module_pools::release);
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

SequencerData *Engine::get_sequencer(ModulePosition parent_pos) {
	auto it = std::find_if(sequencer_data_.begin(), sequencer_data_.end(),
	                       [parent_pos](const auto &data) {
		                       return data.parent_pos == parent_pos;
	                       });
	return it != sequencer_data_.end() ? it : nullptr;
}

auto Engine::remove_sequencer_step(ModulePosition parent_pos)
    -> std::optional<ModulePosition> {
	auto seq_data = get_sequencer(parent_pos);
	assert(seq_data);

	auto &steps = seq_data->steps;
	if (steps.is_empty()) {
		return std::nullopt;
	}
	const auto step_pos = steps.pop().pos;
	delete_module(step_pos);

	seq_data->sequencer->remove_step();
	return step_pos;
}

auto Engine::add_sequencer_step(ModulePosition parent_pos)
    -> std::optional<ModulePosition> {
	auto seq_data = get_sequencer(parent_pos);
	assert(seq_data);

	auto &steps = seq_data->steps;
	if (steps.is_full()) {
		return std::nullopt;
	}

	const auto last_pos = steps.is_empty() ? parent_pos : steps.back().pos;
	const auto new_pos =
	    ModulePosition(last_pos.value + 1); // narrowing ... oh well

	if (module_map_.is_occupied(new_pos) ||
	    new_pos.value >= config::bank_start_idx) {
		return std::nullopt;
	}
	auto step = create_module<SequencerStep>(new_pos);
	if (!step) {
		return std::nullopt;
	}
	seq_data->sequencer->add_step(step);
	steps.push_back(SequencerStepData{step, new_pos});
	return new_pos;
}

const SequencerData &Engine::sequencer_data(ModulePosition parent_pos) const {
	for (const auto &data : sequencer_data_) {
		if (data.parent_pos == parent_pos) {
			return data;
		}
	}
	nst::unreachable();
}

KeyboardData *Engine::get_keyboard(ModulePosition parent_pos) {
	auto it = std::find_if(keyboard_data_.begin(), keyboard_data_.end(),
	                       [parent_pos](const auto &data) {
		                       return data.parent_pos == parent_pos;
	                       });
	return it != keyboard_data_.end() ? it : nullptr;
}

auto Engine::remove_keyboard_key(ModulePosition parent_pos)
    -> std::optional<ModulePosition> {
	auto kbd_data = get_keyboard(parent_pos);
	assert(kbd_data);

	auto &keys = kbd_data->keys;
	if (keys.is_empty()) {
		return std::nullopt;
	}
	const auto key_pos = keys.pop().pos;
	delete_module(key_pos);

	kbd_data->keyboard->remove_key();
	return key_pos;
}

auto Engine::add_keyboard_key(ModulePosition parent_pos)
    -> std::optional<ModulePosition> {
	auto kbd_data = get_keyboard(parent_pos);
	assert(kbd_data);

	auto &keys = kbd_data->keys;
	if (keys.is_full()) {
		return std::nullopt;
	}

	const auto last_pos = keys.is_empty() ? parent_pos : keys.back().pos;
	const auto new_pos =
	    ModulePosition(last_pos.value + 1); // narrowing ... oh well

	if (module_map_.is_occupied(new_pos) ||
	    new_pos.value >= config::bank_start_idx) {
		return std::nullopt;
	}
	auto key = create_module<KeyboardKey>(new_pos);
	if (!key) {
		return std::nullopt;
	}
	key->set_parent(kbd_data->keyboard);
	keys.push_back(KeyboardKeyData{key, new_pos});
	return new_pos;
}

const KeyboardData &Engine::keyboard_data(ModulePosition parent_pos) const {
	for (const auto &data : keyboard_data_) {
		if (data.parent_pos == parent_pos) {
			return data;
		}
	}
	nst::unreachable();
}

} // namespace sndbx