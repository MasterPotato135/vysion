// Test-only definitions for node destructors that are declared in ast/nodes.hpp but not defined in
// the sources included in this snapshot. Not part of the compiler build.
#include <ast/nodes.hpp>

namespace vysionc
{
    nodes::tuple::~tuple() {}
    nodes::Argument::~Argument() {}
    nodes::ArgumentList::~ArgumentList() {}
}
