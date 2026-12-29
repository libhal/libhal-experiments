module actuator_demos;

import std;
import hal;
import hal.util;

void application()
{
  using namespace std::chrono_literals;
  auto console = resources::console();
  hal::write(*console, "[probe] start\n");
  for (int i = 0; i < 3; i++) {
    hal::sleep_for(100ms);
    hal::write(*console, "[probe] 100ms ok\n");
  }
  hal::sleep_for(2s);
  hal::write(*console, "[probe] 2s ok\n");
  resources::pwm();
  hal::write(*console, "[probe] pwm made\n");
  hal::sleep_for(100ms);
  hal::write(*console, "[probe] 100ms after pwm ok\n");
  while (true) {
    hal::sleep_for(1s);
  }
}
