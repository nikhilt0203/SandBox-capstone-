#ifndef SANDBOX_PATCHABLE_HPP_
#define SANDBOX_PATCHABLE_HPP_

#include "audio.hpp"
#include <cstdint>

namespace sndbx {

// Interface between a module and the AudioGraph.
class Patchable {
  public:
	Patchable(std::uint8_t ins, std::uint8_t outs) : ins_{ins}, outs_{outs} {}
	virtual ~Patchable() = default;

	// Creates the required nodes and/or connections in the audio graph. if any
	// operation fails, restores the previous audio graph state and returns
	// false.
	[[nodiscard]] virtual bool link(AudioGraph &graph) = 0;

	// Remove any nodes created in link() from the audio graph
	virtual void unlink(AudioGraph &graph) = 0;

	// Maps 'port' to a point in the audio graph
	[[nodiscard]] virtual AudioPoint patch_point(ModulePort port) const = 0;

	[[nodiscard]] auto num_ins() const { return ins_; }
	[[nodiscard]] auto num_outs() const { return outs_; }

  private:
	std::uint8_t ins_;
	std::uint8_t outs_;
};

} // namespace sndbx
#endif