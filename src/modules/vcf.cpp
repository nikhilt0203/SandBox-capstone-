
#include "vcf.hpp"

namespace sndbx {

bool VCF::link(AudioGraph &graph) {
	return audio::register_devices(graph, {&filter_, filter_id_});
}

void VCF::unlink(AudioGraph &graph) { graph.remove(filter_id_); }

AudioPoint VCF::patch_point(ModulePort port) const {
	// 1:1 w/ AudioStream ports
	return audio::make_patch_point(filter_id_, port.index);
}

float VCF::change_control(ControlChange cc) {
	switch (cc.index) {
	case 0:
		return cutoff_ctrl.change(*this, cutoff_, cc.delta);
	case 1:
		return resonance_ctrl.change(*this, resonance_, cc.delta);
	case 2:
		return fm_depth_ctrl.change(*this, fm_depth_, cc.delta);
	case 3:
		return filter_mode_ctrl.change(*this, filter_mode_, cc.delta);
	};
	nst::unreachable();
}

void VCF::save(File &file) const {
	save_params(file, cutoff_, resonance_, fm_depth_, filter_mode_);
}

void VCF::load(File &file) {
	load_params(file, cutoff_, resonance_, fm_depth_, filter_mode_);
	update_cutoff();
	update_resonance();
	update_fm_depth();
	update_filter_mode();
}

void VCF::update_cutoff() { filter_.frequency(cutoff_); }
void VCF::update_resonance() { filter_.resonance(resonance_); }
void VCF::update_fm_depth() { filter_.octaveControl(fm_depth_); }
void VCF::update_filter_mode() { filter_.filter_type(filter_mode_); }

} // namespace sndbx
