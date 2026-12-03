#pragma once

namespace CE::Input {
    // TODO: Add this into the angelscript bindings
    class KeyRepeat {
        public:
            KeyRepeat(float initial_delay = 0.4f, float repeat_interval = 0.05f)
                : mInitialDelay(initial_delay), mRepeatInterval(repeat_interval) {}

            bool Update(bool is_down, bool just_pressed, float delta_time);

            void Reset();
        private:
            float mInitialDelay;
            float mRepeatInterval;

            float mHeldTime = 0.0f;
            float mRepeatTimer = 0.0f;
    };
}