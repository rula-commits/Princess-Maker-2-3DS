// FluidSynth is not available on 3DS; the game offers its FM soundtrack.
#include "pm2/fluid_gm.hpp"
namespace pm2 {
bool gmMmdBackendReady(const std::filesystem::path&, std::span<const std::uint8_t>,
                       int, std::string& error) {
    error = "General MIDI is not part of the 3DS build";
    return false;
}
std::unique_ptr<MmdPcmStream> createGmMmdDevice(std::span<const std::uint8_t>,
                                                const std::filesystem::path&, int,
                                                std::string& error) {
    error = "General MIDI is not part of the 3DS build";
    return nullptr;
}
}
