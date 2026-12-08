#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "ce_runtime/accs/system.hpp"

namespace CE::ACCS {
    class ACCS;

    class SystemManager {
        public:
            SystemManager(Dependencies& deps) : mDepdencies(&deps) {}

            template<typename T, typename... Args>
            T& RegisterSystem(FrameUpdateType types, Args&&... args) {
                static_assert(std::is_base_of_v<ISystem, T>,
                    "T must inherit from ISystem");

                auto system = std::make_unique<T>(
                    std::forward<Args>(args)...
                );

                T& ref = *system;
                RegisterSystem(types, std::move(system));
                return ref;
            }

            void RegisterSystem(FrameUpdateType types, std::unique_ptr<ISystem> system) {
                if (types == FrameUpdateType::None) {
                    throw std::invalid_argument("System must have at least one update type");
                }
                if (!system) {
                    throw std::invalid_argument("System instance is required");
                }
                mSystems.emplace_back(std::move(system), types);
            }

            void Update(float dt, FrameUpdateType type, World& world) {
                if (type == FrameUpdateType::None) {
                    return;
                }

                if (!mDepdencies) {
                    throw std::logic_error("SystemManager has no ACCS instance");
                }

                for (auto& entry : mSystems) {
                    if (HasFlag(entry.types, type)) {
                        entry.system->Update(dt, type, world, *mDepdencies);
                    }
                }
            }

            void SetACCS(Dependencies& accs) {
                mDepdencies = &accs;
            }

        private:
            struct SystemEntry {
                std::unique_ptr<ISystem> system;
                FrameUpdateType types;

                SystemEntry(std::unique_ptr<ISystem> system, FrameUpdateType types)
                    : system(std::move(system)), types(types) {}
            };

            std::vector<SystemEntry> mSystems;
            Dependencies* mDepdencies;
    };
}
