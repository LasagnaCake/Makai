#undef DEBUG
#define DEBUG(...)		CTL::IO::write(__VA_ARGS__)
#undef DEBUGLN
#define DEBUGLN(...)	DEBUG( __VA_ARGS__, "\n")
