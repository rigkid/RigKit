#include "app.h"
#include "core/RigKitEngine.h"

#include <memory>

int main(int argc, char* argv[]) {
	auto app = std::make_unique<LocationVrApp>();
	auto* raw = app.get();
	rigkit::RigKitEngine engine(std::move(app), {}, argc, argv);
	engine.run();
	return raw->smokeFailed() ? 1 : 0;
}
