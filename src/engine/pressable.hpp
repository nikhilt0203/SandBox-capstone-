#ifndef SANDBOX_PRESSABLE_HPP_
#define SANDBOX_PRESSABLE_HPP_

namespace sndbx {

// Interface for a pressable module
class Pressable {
  public:
	virtual ~Pressable() = default;
	virtual void on_press() = 0;
	virtual void on_release() = 0;
};

} // namespace sndbx

#endif