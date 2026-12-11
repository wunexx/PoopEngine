#include "core/Engine.h"

int main() {
	Engine engine(POOP_GAME);
	engine.Run();
	return engine.Failed() ? 1 : 0;
}
