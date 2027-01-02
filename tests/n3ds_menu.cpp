// The big buttons must click exactly the option they show.
#include "../platform/n3ds/n3ds_menu.hpp"
#include "../platform/n3ds/n3ds_voice.hpp"
#include "../platform/n3ds/n3ds_awards.hpp"
#include "../platform/n3ds/n3ds_frame.hpp"
#include "pm2/new_game_setup.hpp"
#include "pm2/pc98_system_palette.hpp"
#include "pm2/pm2_renderer.hpp"
#include <chrono>
#include <random>
#include "pm2/retail_session.hpp"
#include "pm2/retail_shell_bridge.hpp"
#include <cstdio>
#include <filesystem>
#include <map>
#include "pm2/game_state_view.hpp"
#include "pm2/host_screen_context.hpp"
#include "pm2/pc98_layout.hpp"
#include "pm2/presentation_input.hpp"
#include "pm2/pc98_text.hpp"
#include "pm2/ui_layout_registry.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <stdexcept>

static int checks = 0;
static void expect(bool ok, const std::string& what) {
    ++checks;
    if (!ok) throw std::runtime_error(what);
}
// Every choice, item and effect in the published scripts.
static const char* const kNames[] = {"\x47\x45\x4e\x45\x52\x41\x4c\x20\x4d\x49\x44\x49\x28\x82\x66\x82\x6c\x29", "\x81\x75\x82\xa8\x97\xbf\x97\x9d\x83\x52\x83\x93\x83\x4e\x81\x5b\x83\x8b\x81\x76", "\x81\x75\x83\x5f\x83\x93\x83\x58\x83\x70\x81\x5b\x83\x65\x83\x42\x81\x5b\x81\x76", "\x81\x75\x95\x90\x93\xac\x89\xef\x81\x76", "\x81\x75\x89\xa4\x8d\x91\x8c\x7c\x8f\x70\x8d\xd5\x81\x76", "\x82\xa2\x82\xa2\x82\xa6", "\x82\xa2\x82\xc9\x82\xb5\x82\xa6\x82\xcc\xd0\xd9\xb8", "\x82\xa2\x82\xe2\x82\xb1\x82\xcc\x82\xdc\x82\xdc\x82\xbe", "\x82\xa2\x82\xe2\x81\x43\x82\xbb\x82\xcc\x82\xdc\x82\xdc\x82\xbe", "\x82\xa8\x82\xb1\x82\xc3\x82\xa9\x82\xa2", "\x82\xa8\x82\xb5\x82\xc6\x82\xe2\x82\xa9\x82\xc8\x8e\x71\x82\xc9", "\x82\xa8\x90\x6c\x8c\x60", "\x82\xa8\x90\xe0\x8b\xb3", "\x82\xa9\x82\xdc\x82\xed\x82\xc8\x82\xa2", "\x82\xb1\x82\xcc\x95\xfb\x90\x6a\x82\xc5\x82\xa2\x82\xb1\x82\xa4", "\x82\xb1\x82\xf1\x96\x5f", "\x82\xb5\x82\xc8\x82\xa2", "\x82\xbb\x82\xcc\x91\xbc\x82\xcc\x98\x62\x91\xe8", "\x82\xc6\x82\xc9\x82\xa9\x82\xad\x8f\xe4\x95\x76\x82\xc8\x8e\x71\x82\xc9", "\x82\xc8\x82\xf1\x82\xc5\x82\xe0\x89\xae", "\x82\xcd\x82\xa2", "\x82\xd0\x82\xc6\x82\xc6\x82\xab\x82\xcc\x95\xca\x82\xea", "\x82\xd9\x82\xa8\x82\xc1\x82\xc4\x82\xa8\x82\xad", "\x82\xe2\x82\xdf\x82\xc4\x82\xa8\x82\xad", "\x82\xe2\x82\xdf\x82\xe9", "\x83\x4a\x83\x89\x81\x5b", "\x83\x50\x81\x5b\x83\x4c", "\x83\x56\x83\x8b\x83\x4e\x82\xcc\x8a\x5a", "\x83\x56\x83\x8b\x83\x4e\x82\xcc\xc4\xde\xda\xbd", "\x83\x58\x83\x50\x83\x57\x83\x85\x81\x5b\x83\x8b\x82\xc9\x91\x67\x82\xdd\x8d\x9e\x82\xde", "\x83\x58\x83\x50\x83\x57\x83\x85\x81\x5b\x83\x8b\x82\xf0\x8e\xc0\x8d\x73", "\x83\x58\x83\x65\x81\x5b\x83\x5e\x83\x58", "\x83\x5f\x83\x43\x83\x47\x83\x62\x83\x67\x82\xb3\x82\xb9\x82\xe9", "\x83\x65\x83\x42\x81\x5b\x83\x4a\x83\x62\x83\x76", "\x83\x67\x83\x51\x83\x67\x83\x51\x82\xcc\x95\x9e", "\x83\x68\x83\x89\x83\x53\x83\x93\x82\xcc\x89\xe5", "\x83\x6f\x83\x4a\x83\x93\x83\x58", "\x83\x72\xb0\xc5\xbd\x82\xcc\x8e\xf1\x8f\xfc\x82\xe8", "\x83\x76\x83\x8d\x83\x74\x83\x42\x81\x5b\x83\x8b", "\x83\x7e\x83\x58\x83\x8a\x83\x8b\x82\xcc\x8a\x5a", "\x83\x84\x83\x7e\x8e\xf0\x8f\xea", "\x83\x86\x83\x6a\xba\xb0\xdd\x82\xcc\x8a\x70\x93\x4a", "\x83\x86\x81\x5b\x83\x55\x81\x5b\x83\x66\x83\x42\x83\x58\x83\x4e\x82\xf0\x8d\xec\x82\xe9", "\x83\x8c\x83\x55\x81\x5b\x82\xcc\xc4\xde\xda\xbd", "\x83\x94\xa7\xd9\xb7\xad\xd8\xb1\x82\xcc\x8c\x95", "\x95\x73\x97\x70\x95\x69\x82\xf0\x94\x84\x82\xe9", "\x97\x5e\x82\xa6\x82\xc8\x82\xa2", "\x97\x5e\x82\xa6\x82\xe9", "\x97\xbc\x8e\xe8\x93\x53\x8c\x95", "\x97\x5c\x92\xe8\x82\xf0\x95\xcf\x8d\x58\x82\xb7\x82\xe9", "\x90\x6c\x8b\x9b\x82\xcc\x97\xdc", "\x8d\xa1\x82\xdc\x82\xc5\x92\xca\x82\xe8", "\x8e\x64\x97\xa7\x89\xae", "\x8b\x78\x82\xdd\x82\xf0\x82\xa0\x82\xb0\x82\xe9", "\x8b\x78\x91\xa7\x82\xb7\x82\xe9", "\x91\xcc\x97\xcd", "\x91\xcc\x8f\x64\x82\xf0\x8c\x79\x82\xad\x82\xb7\x82\xe9", "\x8d\xec\x95\x69\x82\xf0\x95\x60\x82\xad", "\x8c\x58\x8d\x91\x82\xcc\x83\x8d\x81\x5b\x83\x75", "\x93\x7e\x95\xa8\x82\xcc\x95\x9e", "\x8c\x95\x8f\x70", "\x95\xd7\x8b\xad\x82\xcc\x82\xb1\x82\xc6", "\x96\x6b\x95\x94", "\x88\xe3\x89\x40", "\x93\xec\x95\x94", "\x90\xe8\x82\xc1\x82\xc4\x82\xe0\x82\xe7\x82\xa4", "\x8e\xfb\x8a\x6e\x8d\xd5\x82\xc9\x8e\x51\x89\xc1\x82\xb5\x82\xc8\x82\xa2", "\x8e\xfb\x8a\x6e\x8d\xd5\x82\xd6\x8d\x73\x82\xad", "\x8e\xe6\x82\xe8\x8f\xc1\x82\xb5", "\x8e\x69\x8b\xb3", "\x96\xbc\x8f\xe6\x82\xe8\x8f\x6f\x82\xe9", "\x96\xbc\x8f\xa0\x82\xcc\x8a\x47\x95\x4d", "\x8a\xec\x82\xf1\x82\xc5\x94\x84\x82\xe9", "\x8d\x91\x89\xa4", "\x8e\xb7\x8e\x96", "\x95\xe6\x8e\xe7", "\x94\x84\x82\xe9", "\x89\xc4\x95\xa8\x82\xcc\x95\x9e", "\x96\xe9\x82\xcc\x93\x61\x93\xb0", "\x91\xe5\x90\x62", "\x97\x64\x90\xb8\x82\xcc\x96\xa8", "\x96\xba\x82\xcc\x8b\x41\x82\xe8\x82\xf0\x91\xd2\x82\xc2", "\x96\xba\x82\xf0\x93\xad\x82\xa9\x82\xb9\x82\xe9", "\x96\xba\x82\xf0\x92\x62\x82\xa6\x82\xe9", "\x8e\x71\x8e\xe7", "\x8e\xe7\x8c\xec\x90\xaf\x82\xc9\x8b\x46\x82\xe9", "\x88\xc0\x90\xc3", "\x89\xc6\x82\xc9\x8b\x41\x82\xe8\x82\xdc\x82\xb7", "\x89\xc6\x82\xcc\x8e\xe8\x93\x60", "\x89\xc6\x92\xeb\x8b\xb3\x8e\x74", "\x8f\x68\x89\xae", "\x8a\xf1\x95\x74\x82\xb7\x82\xe9", "\x92\x9e\x95\x50", "\x8f\xab\x8c\x52", "\x8e\x52", "\x8d\xb6\x8a\xaf", "\x93\x58\x82\xf0\x8f\x6f\x82\xe9", "\x89\xf5\x96\xfc\x8a\xdb", "\x89\xb6\x8e\x92\x82\xcc\x8c\x95", "\x88\xab\x96\x82\x82\xcc\x82\xd8\xdd\xc0\xde\xdd\xc4", "\x88\xab\x96\x82\x82\xcc\x83\x68\x83\x8c\x83\x58", "\x90\xed\x82\xa2\x82\xf0\x92\xa7\x82\xde", "\x90\xed\x82\xa4", "\x8f\xb3\x92\x6d\x82\xb7\x82\xe9", "\x93\x8a\x82\xb0\xe0\x84\xe1\xef", "\x8d\x52\x96\x82\x97\xcd", "\x8e\x9d\x82\xbf\x95\xa8", "\x92\xa7\x90\xed\x82\xf0\x8e\xf3\x82\xaf\x82\xe9", "\x8d\x55\x8c\x82\x82\xb7\x82\xe9", "\x8b\xb3\x89\xef", "\x97\xbf\x97\x9d\x89\xae", "\x92\x66\x82\xb6\x82\xc4\x94\x84\x82\xe7\x82\xc8\x82\xa2", "\x92\x66\x82\xe9", "\x8e\x9e\x82\xf0\x8d\x8f\x82\xde", "\x8e\x9e\x82\xf0\x96\xdf\x82\xb7", "\x8e\x9e\x8a\xd4\x82\xf0\x96\xdf\x82\xb7", "\x8e\x9e\x8a\xd4\x82\xf0\x8b\x4c\x98\x5e\x82\xb7\x82\xe9", "\x8f\x91\x95\xa8", "\x8d\xc5\x8f\x89\x82\xa9\x82\xe7\x8e\x6e\x82\xdf\x82\xe9", "\x96\xd8\x83\x52\x83\x8a", "\x96\xd8\x96\xc8\x82\xcc\xc4\xde\xda\xbd", "\x93\x8c\x95\xfb\x95\xd0\x90\x6e\x8c\x95", "\x93\x8c\x95\x94", "\x8a\x69\x93\xac\x8f\x70", "\x8b\xc9\x8a\x79\x92\xb9\x82\xcc\x97\x91", "\x95\x90\x8a\xed\x89\xae", "\x95\x90\x90\x5f\x82\xcc\x8c\x95", "\x95\x90\x8e\xd2\x8f\x43\x8d\x73\x82\xc9\x8f\x6f\x82\xb7", "\x8b\x43\x95\x69", "\x95\x58\x82\xcc\x82\xa9\x82\xaf\x82\xe7", "\x8a\x43", "\x8e\xbd\x8d\x95\x82\xcc\x83\x45\x83\x8d\x83\x52", "\x96\xb3\x93\x47\x82\xcc\x8e\x77\x97\xd6", "\x96\xb3\x97\x9d\x82\xcd\x82\xb3\x82\xb9\x82\xc8\x82\xa2", "\x96\xb3\x8e\x8b\x82\xb7\x82\xe9", "\x95\x83", "\x8e\xeb\x90\x6c", "\x94\x4c\x82\xcc\x8a\xe1\x90\xce", "\x94\x4c\x82\xcc\x8a\xe1\x90\xce\x82\xf0\x95\xd4\x82\xb3\x82\xc8\x82\xa2", "\x89\xa4\x94\xdc", "\x89\xa4\x89\xc6\x82\xcc\x92\x47\x8b\xd5", "\x94\x92\x8d\x95\x89\x74\x8f\xbb", "\x94\xe7\x82\xcc\x8a\x5a", "\x8a\xc4\x8e\x8b", "\x92\x85\x91\xd6\x82\xa6\x82\xb3\x82\xb9\x82\xe9", "\x92\x6d\x94\x5c", "\x97\xe7\x96\x40", "\x90\x5f\x8a\x77", "\x97\xb3\x82\xcc\x88\xe2\x90\xd5\x82\xf0\x8b\x8e\x82\xe9", "\x8b\xd8\x97\xcd", "\x90\xb8\x97\xec\x82\xcc\x8e\x77\x97\xd6", "\x96\xf1\x91\xa9\x82\xb7\x82\xe9", "\x8f\x49\x97\xb9\x82\xb7\x82\xe9", "\x8a\x47\x89\xe6", "\x90\x45\x8b\xc6\x88\xc0\x92\xe8\x8f\x8a", "\x93\xf7\x97\xbf\x97\x9d", "\x94\x77\x82\xf0\x92\xe1\x82\xad\x82\xb7\x82\xe9", "\x94\x77\x82\xf0\x8d\x82\x82\xad\x82\xb7\x82\xe9", "\x8e\xa9\x91\x52\x89\xc8\x8a\x77", "\x8e\xa9\x97\x52\x8d\x73\x93\xae", "\x8e\x8a\x95\x9f\x82\xcc\x83\x70\x83\x93\x95\xb2", "\x95\x91\x97\x78", "\x90\x46\x8b\x43", "\x90\xbc\x95\x94", "\x8c\xa9\x93\xa6\x82\xb7", "\x90\x65\x8e\x71\x82\xcc\x8c\xea\x82\xe7\x82\xa2", "\x8a\x70\x93\x4a\x82\xf0\x93\x6e\x82\xb7", "\x8b\x96\x82\xb7", "\x8e\x8d\x95\xb6", "\x8e\x8d\x8f\x57", "\x98\x62\x82\xb5\x82\xa9\x82\xaf\x82\xe9", "\x98\x62\x82\xb5\x82\xf0\x82\xb7\x82\xe9", "\x97\x55\x98\x66\x82\xcc\x8d\x81\x90\x85", "\x90\xe0\x8b\xb3\x82\xb7\x82\xe9", "\x96\x4c\x93\xfb\x8a\xdb", "\x8b\x4d\x95\x77\x90\x6c\x82\xcc\x83\x8a\x83\x93\x83\x4f", "\x94\x83\x82\xa4", "\x94\x83\x82\xed\x82\xc8\x82\xa2", "\x94\x83\x95\xa8\x82\xb7\x82\xe9", "\x94\x83\x95\xa8\x82\xf0\x82\xb7\x82\xe9", "\x8c\x52\x8a\x77", "\x94\x5f\x8f\xea", "\x8b\xdf\x8a\xf1\x82\xe7\x82\xc8\x82\xa2", "\x8b\xdf\x8a\xf1\x82\xe9", "\x8b\xdf\x89\x71\x8b\x52\x8e\x6d", "\x8b\xdf\x8d\xa0\x82\xcc\x92\xb2\x8e\x71", "\x95\xd4\x82\xb5\x82\xc4\x82\xa0\x82\xb0\x82\xe9", "\x93\xa6\x82\xb0\x82\xe9", "\x93\xb9\x8b\xef\x82\xf0\x8e\x67\x82\xa4", "\x93\xb9\x89\xbb\x8e\x74", "\x8e\xf0\x8f\xea", "\x93\x53\x82\xcc\x92\x5a\x8c\x95", "\x93\x53\x82\xcc\x8a\x5a", "\x93\x53\x82\xcc\x92\xb7\x8c\x95", "\x8b\xe2\x90\x46\x82\xcc\x96\xd1\x94\xe7", "\x93\xba\x82\xcc\x8c\x95", "\x8d\xbd\x9b\xe7\x8e\x71", "\x96\xe5\x94\xd4", "\x89\x42\x82\xea\x82\xe9", "\x8e\x47\x89\xdd\x89\xae", "\x90\xc2\x94\x4e\x95\x90\x8a\xaf", "\x90\x48\x82\xd7\x82\xc8\x82\xa2", "\x90\x48\x82\xd7\x82\xe9", "\x90\x48\x8e\x96\x82\xb7\x82\xe9", "\x94\xaf\x8c\x8b\x82\xa2", "\x96\x82\x97\xcd", "\x96\x82\x90\xab\x82\xcc\x97\xcd\x82\xf0\x82\xe0\x82\xe7\x82\xa4", "\x96\x82\x96\x40", "\x96\x82\x96\x40\x82\xf0\x8e\x67\x82\xa4", "\x96\x82\x96\x40\x8b\x5a\x8f\x70", "\x8b\x9b\x8a\x4c\x97\xbf\x97\x9d", "\x96\xd9\x82\xc1\x82\xc4\x82\xa2\x82\xe9", "\x97\xb4\x82\xcc\x83\x8c\x83\x49\x83\x5e\x2d\x83\x68", "\x82\x50\x82\x4f\x82\x4f\x82\x4f\x82\x66\x82\xc5\x94\x84\x82\xe9", "\x82\x50\x82\x54\x82\x4f\x82\x4f\x82\x66\x82\xc5\x94\x84\x82\xe9", "\x82\x51\x82\x4f\x82\x4f\x82\x66\x95\xa5\x82\xa4", "\x82\x64\x82\x6c\x82\x72\x83\x81\x83\x82\x83\x8a\x82\xf0\x8e\x67\x97\x70\x82\xb5\x82\xc8\x82\xa2", "\x82\x64\x82\x6c\x82\x72\x83\x81\x83\x82\x83\x8a\x82\xf0\x91\x53\x82\xc4\x8e\x67\x97\x70\x82\xb7\x82\xe9", "\x82\x65\x82\x6c\x89\xb9\x8c\xb9", "\x82\x6c\x82\x68\x82\x63\x82\x68\x28\x4d\x54\x2d\x33\x32\x29", "\x82\x6c\x82\x68\x82\x63\x82\x68\x89\xb9\x8c\xb9\x82\xf0\x8e\x67\x97\x70\x82\xb5\x82\xc8\x82\xa2", "\x82\x6c\x82\x68\x82\x63\x82\x68\x89\xb9\x8c\xb9\x82\xf0\x8e\x67\x97\x70\x82\xb7\x82\xe9", "\xbb\xc5\xc4\xd8\xb3\xd1", "\xd0\xbd\xd8\xd9\x82\xcc\x8a\x5a", "\xd0\xbd\xd8\xd9\x8c\x95"};
static const char* const kEffects[] = {"\x91\xcc\x97\xcd\x2b\x31\x30\x20\xbd\xc4\xda\xbd\x2d\x31\x30", "\x91\xcc\x97\xcd\x2b\x31\x35\x20\x91\xcc\x8f\x64\x2b\x31\x2e\x32", "\x8e\x67\x82\xa4\x82\xc6\x82\xe2\x82\xb9\x82\xe9", "\x8e\x67\x82\xa4\x82\xc6\xca\xde\xbd\xc4\x55\x50", "\x8a\xb4\x8e\xf3\x2b\x31\x32", "\x8a\xb4\x8e\xf3\x2b\x34\x30\x20\xd3\xd7\xd9\x2d\x33\x30", "\x8a\xb4\x8e\xf3\x2b\x35\x20\xbd\xc4\xda\xbd\x2d\x34\x30", "\x90\xed\x8e\x6d\x95\x5d\x89\xbf\x2b\x32\x30", "\x8d\x52\x96\x82\x2b\x35", "\x8d\x55\x2b\x32\x35\x20\x96\x68\x2b\x31\x30\x20\x90\xed\x2b\x31\x38", "\x8d\x55\x8c\x82\x2b\x31\x32\x20\x90\xed\x8b\x5a\x2d\x32", "\x8d\x55\x8c\x82\x2b\x31\x32\x20\x8b\x43\x95\x69\x2b\x35\x30", "\x8d\x55\x8c\x82\x2b\x31\x38\x20\x96\x68\x8c\xe4\x2d\x34", "\x8d\x55\x8c\x82\x2b\x32\x30", "\x8d\x55\x8c\x82\x2b\x32\x30\x20\x90\xed\x8b\x5a\x2b\x31\x30", "\x8d\x55\x8c\x82\x2b\x33", "\x8d\x55\x8c\x82\x2b\x33\x30\x81\x43\x90\xed\x8b\x5a\x2b\x32\x30", "\x8d\x55\x8c\x82\x2b\x36", "\x8d\x55\x8c\x82\x2b\x39", "\x8d\x55\x8c\x82\x97\x70", "\x8b\x43\x95\x69\x2b\x31\x30", "\x8b\x43\x95\x69\x2b\x31\x35", "\x8b\x43\x95\x69\x2b\x32\x35", "\x8b\x43\x95\x69\x2b\x34\x30", "\x92\x6d\x94\x5c\x2b\x38", "\x90\x46\x8b\x43\x2b\x31\x30", "\x90\x46\x8b\x43\x2b\x32\x30\x20\x8b\x43\x95\x69\x2b\x32\x30", "\x90\x46\x8b\x43\x2b\x32\x38\x20\x8d\x52\x96\x82\x2b\x31\x32", "\x90\x46\x8b\x43\x2b\x34\x30", "\x90\x46\x8b\x43\x2b\x34\x35\x20\xd3\xd7\xd9\x2d\x31\x30\x30", "\x90\x46\x8b\x43\x2b\x35\x30\x20\xd3\xd7\xd9\x2d\x32\x30", "\x8c\x7c\x8f\x70\x2b\x35\x30", "\x96\x68\x8c\xe4\x2b\x31\x34\x20\x90\xed\x8b\x5a\x2d\x33", "\x96\x68\x8c\xe4\x2b\x31\x38\x20\x90\xed\x8b\x5a\x2d\x31\x35", "\x96\x68\x8c\xe4\x2b\x32\x20\x90\x46\x8b\x43\x2b\x35\x30", "\x96\x68\x8c\xe4\x2b\x32\x32\x20\x8d\x52\x96\x82\x2b\x31\x35", "\x96\x68\x8c\xe4\x2b\x33", "\x96\x68\x8c\xe4\x2b\x38", "\x82\x67\x82\x6f\x89\xf1\x95\x9c", "\x82\x6c\x82\x6f\x82\xaa\x8c\xb8\x82\xe7\x82\xc8\x82\xa2", "\xbd\xc4\xda\xbd\x2d\x33\x30\x20\x91\xcc\x8f\x64\x2b\x30\x2e\x33", "\xbd\xc4\xda\xbd\x2d\x35\x30\x20\x91\xcc\x8f\x64\x2b\x31\x2e\x30"};

static const pm2::PresentationInputViewport kView{0, 40, 640, 400};

// Tap every spot of the screen; each item found must click its own target.
static void tapAll(const pm2::PM2GameStateView& view, std::size_t items, bool back,
                   const pm2::Pc98GlyphAtlas* glyphs, const std::string& picture) {
    pm2::HostScreenContext context;
    context.beginRetailSession();
    const auto targets = pm2::build_ui_layout_details(view, context).focus_targets;
    const auto menu = n3dsReadMenu(view, context, kView, 0, false);
    expect(menu.items.size() == items, "item count " + std::to_string(menu.items.size()));
    expect(menu.canGoBack == back, "back button");
    n3dsShowMenu(menu, glyphs);
    expect(n3dsMenuVisible(), "visible");
    std::vector<int> hits(items);
    int backs = 0;
    for (int y = 0; y < 240; y += 2) for (int x = 0; x < 320; x += 2) {
        if (menu.mainMenu && y >= 209 && x >= 126) continue; // Achievements button
        const auto click = n3dsMenuPress(x, y);
        if (!n3dsMenuVisible()) { // the Picture button
            n3dsMenuPress(160, 230);
            expect(n3dsMenuVisible(), "menu comes back");
            continue;
        }
        if (!click.valid) continue;
        if (click.right) { ++backs; continue; }
        const auto* hit = pm2::hit_test_focus_target(targets, click.x - kView.x, click.y - kView.y);
        expect(hit != nullptr, "click lands on an option");
        if (hit->semantic_id >= 0 && hit->semantic_id < int(items)) {
            expect(menu.items[hit->semantic_id].frameX == click.x &&
                   menu.items[hit->semantic_id].frameY == click.y, "right option");
            ++hits[hit->semantic_id];
        } else ++backs;
    }
    for (const int count : hits) expect(count * 4 >= 70 * 34, "button big enough: " + std::to_string(count));
    expect((backs > 0) == back, "back works");
    n3dsMenuRelease();
    const std::uint8_t* pixels = nullptr;
    n3dsMenuPicture(pixels);
    if (!picture.empty()) {
        std::ofstream out(picture, std::ios::binary);
        out << "P6 320 240 255\n";
        for (int i = 0; i < 320 * 240; ++i) out.write(reinterpret_cast<const char*>(pixels + i * 4), 3);
    }
}

// Shop: all goods over the game's pages and ours. Uses the same priority as
// the engine's own pointer code: page, then equipment button, card, cancel.
static void shop(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    using L = pm2::Pc98WIDMULTShopLayout;
    for (const int total : {1, 6, 7, 11, 12, 13, 20, 30})
        for (const bool equipment : {false, true}) {
            pm2::PM2GameStateView view;
            view.pendingInput = pm2::PendingInputKind::Dialog;
            view.pendingNative = "ITEMSLCT";
            view.pendingItemSelectorType = 1;
            view.item.cancelEnabled = true;
            view.item.functionEnabled = equipment;
            view.pendingOptionCount = total;
            const char* goods[] = {"\x82\xb1\x82\xf1\x96\x5f", "\x93\xba\x82\xcc\x8c\x95", "\x93\x53\x82\xcc\x92\x5a\x8c\x95",
                "\x93\x53\x82\xcc\x92\xb7\x8c\x95", "\x97\xbc\x8e\xe8\x93\x53\x8c\x95", "\x94\xe7\x82\xcc\x8a\x5a"};
            const char* effects[] = {"\x8d\x55\x8c\x82+3", "\x8d\x55\x8c\x82+6", "\x8d\x55\x8c\x82+9",
                "\x8d\x55\x8c\x82+12 \x90\xed\x8b\x5a-2", "\x8d\x55\x8c\x82+18 \x96\x68\x8c\xe4-4", "\x96\x68\x8c\xe4+8"};
            for (int i = 0; i < total; ++i) {
                view.pendingOptions.push_back(goods[i % 6]);
                view.pendingOptionExtra.push_back(effects[i % 6]);
                view.pendingOptionGold.push_back(100 + i);
            }
            pm2::HostScreenContext context;
            context.beginRetailSession();
            std::vector<int> found(total);
            int removed = 0, steps = 0;
            bool backWorks = false;
            n3dsShowMenu({}, glyphs);
            for (bool more = true; more && steps < 40; ++steps) {
                const auto targets = pm2::build_ui_layout_details(view, context).focus_targets;
                n3dsShowMenu(n3dsReadMenu(view, context, kView, -1, false), glyphs);
                if (steps == 0 && total == 20 && equipment && !out.empty()) {
                    const std::uint8_t* pixels = nullptr;
                    n3dsMenuPicture(pixels);
                    std::ofstream file(out + "/shop.ppm", std::ios::binary);
                    file << "P6 320 240 255\n";
                    for (int i = 0; i < 320 * 240; ++i) file.write(reinterpret_cast<const char*>(pixels + i * 4), 3);
                }
                const auto engine = [&](const N3dsMenuClick& c) {
                    int best = -1, rank = 9;
                    for (const auto& t : targets) {
                        if (!t.bounds.contains(c.x - kView.x, c.y - kView.y)) continue;
                        const int id = t.semantic_id;
                        const int r = id == L::pageDownSemanticId || id == L::pageUpSemanticId ? 0
                            : id == L::removeWeaponSemanticId || id == L::removeArmorSemanticId ? 1
                            : id == L::cancelSemanticId ? 3 : 2;
                        if (r < rank) { rank = r; best = id; }
                    }
                    return best;
                };
                for (int y = 25; y < 210; y += 9) for (int x = 6; x < 316; x += 12) {
                    const auto c = n3dsMenuPress(x, y);
                    if (!c.valid) continue;
                    const int id = engine(c);
                    if (id >= 0 && id < total) ++found[id];
                    else { expect(id == L::removeWeaponSemanticId || id == L::removeArmorSemanticId, "card click"); ++removed; }
                }
                const auto back = n3dsMenuPress(250, 225);
                backWorks = back.valid && engine(back) == L::cancelSemanticId;
                expect(backWorks, "shop back");
                // Next: our page turns without a click; the last one clicks the game's.
                more = false;
                const auto before = n3dsMenuPress(20, 40);
                const auto next = n3dsMenuPress(178, 225);
                if (next.valid) {
                    expect(engine(next) == L::pageUpSemanticId, "game's next page");
                    ++view.item.page;
                    more = true;
                } else {
                    const auto after = n3dsMenuPress(20, 40);
                    more = after.valid && (after.x != before.x || after.y != before.y);
                }
                n3dsMenuRelease();
            }
            for (int i = 0; i < total; ++i) expect(found[i] > 0, "good " + std::to_string(i) + " of " + std::to_string(total) + " reachable");
            expect((removed > 0) == equipment, "equipment buttons");
        }
}

static void save(const std::string& out, const char* name) {
    if (out.empty()) return;
    const std::uint8_t* pixels = nullptr;
    n3dsMenuPicture(pixels);
    std::ofstream file(out + "/" + name + ".ppm", std::ios::binary);
    file << "P6 320 240 255\n";
    for (int i = 0; i < 320 * 240; ++i) file.write(reinterpret_cast<const char*>(pixels + i * 4), 3);
}

// New game: go through every question with the big buttons and the engine's code.
static void setup(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    using Stage = pm2::NewGameSetupStage;
    pm2::PM2GameStateView view;
    view.pendingInput = pm2::PendingInputKind::NewGameSetup;
    view.newGameSetup.stage = Stage::FamilyName;
    pm2::HostScreenContext context;
    context.beginRetailSession();
    const auto show = [&] { n3dsShowMenu(n3dsReadMenu(view, context, kView, 0, false), glyphs);
                            expect(n3dsMenuVisible(), "setup page"); };
    const auto tap = [&](int x, int y, bool click) {
        show();
        const auto c = n3dsMenuPress(x, y);
        n3dsMenuRelease();
        expect(c.valid == click, "setup tap " + std::to_string(x) + "," + std::to_string(y));
        if (!click) return;
        const auto target = pm2::hitTestNewGameSetup(view.newGameSetup, (c.x - kView.x) / 8, c.y - kView.y, c.right);
        expect(target.has_value(), "engine accepts the tap");
        pm2::applyNewGameSetupTarget(view.newGameSetup, *target);
        if (view.newGameSetup.stage != Stage::Complete) show();
    };
    const auto key = [&](int i) { tap(4 + i / 5 * 26 + 12, 39 + i % 5 * 34 + 16, true); };
    for (int i = 0; i < 60; ++i) { // every letter
        view.newGameSetup.nameBuffer.clear();
        key(i);
        if (i != 48 && i != 49)
            expect(view.newGameSetup.nameBuffer == pm2::newGameSetupNameButton(i + 1), "letter " + std::to_string(i));
    }
    view.newGameSetup.nameBuffer.clear();
    tap(260, 225, true); // Done without a name
    expect(view.newGameSetup.namePrompt == 4, "asks for a name");
    key(5); key(49); key(0); // ka, voiced: ga, a
    expect(view.newGameSetup.nameBuffer == "\x83\x4b\x83\x41", "ga a");
    tap(150, 225, true); // Delete
    expect(view.newGameSetup.nameBuffer == "\x83\x4b", "delete");
    save(out, "name");
    tap(260, 225, true);
    expect(view.newGameSetup.stage == Stage::DaughterName, "on to her name");
    key(1); tap(260, 225, true);
    expect(view.newGameSetup.stage == Stage::DaughterBirthday, "on to her birthday");
    show(); save(out, "month");
    tap(4 + 1 * 105 + 50, 22 + 2 * 46 + 20, false); // August
    show(); save(out, "day");
    tap(4 + 2 * 45 + 20, 22 + 2 * 37 + 15, true);   // 17
    expect(view.newGameSetup.daughterBirthday.month == 8 && view.newGameSetup.daughterBirthday.day == 17, "17 August");
    expect(view.newGameSetup.stage == Stage::GuardianAge, "on to age");
    tap(4 + 3 * 63 + 30, 60, true); tap(4 + 0 * 63 + 30, 120, true); // 3, 5
    expect(view.newGameSetup.guardianAge == 35, "age 35, got " + std::to_string(view.newGameSetup.guardianAge));
    save(out, "age");
    tap(160, 180, true);
    expect(view.newGameSetup.stage == Stage::GuardianBirthday, "on to your birthday");
    tap(30, 40, false); tap(20, 40, true); // 1 January
    expect(view.newGameSetup.stage == Stage::BloodType, "on to blood type");
    show(); save(out, "blood");
    tap(240, 145, true);
    expect(view.newGameSetup.stage == Stage::Complete && view.newGameSetup.bloodType == 3, "type AB");
}

static int indexOf(const std::string& id) {
    for (int i = 0; i < n3dsAwardCount(); ++i) if (id == n3dsAward(i).id) return i;
    throw std::runtime_error("no award " + id);
}
static void awards() {
    std::map<std::string, int> v;
    const auto read = [&](const std::string& n) { const auto f = v.find(n); return f == v.end() ? 0 : f->second; };
    const std::string file = "awards-test.txt";
    std::remove(file.c_str());
    N3dsAwardTracker t;
    t.open(file);
    const auto run = [&](const char* program) { return t.update(program, read); };
    const auto has = [&](const char* id) { return t.earned(indexOf(id)); };
    v["P_NENREI"] = 10;
    v["H_KAJI"] = 999; // left over before a game has begun
    run("START.TXT"); run("PARAINIT.TXT"); run("EEWK01.TXT"); run("OPENING.TXT");
    expect(t.earnedCount() == 0, "nothing before the game begins");
    v["H_KAJI"] = 0;
    expect(run("MAINLOOP.TXT").size() == 1 && has("age10"), "game begun");
    // work with a failed day, then a perfect month, then the same job twice running
    const auto work = [&](const char* job, int days, int good) {
        v["WORK_DAYS"] = v["SUCCESS_DAYS"] = 0; run(job);
        for (int d = 1; d <= days; ++d) { v["WORK_DAYS"] = d; if (d <= good) v["SUCCESS_DAYS"] = d; run(job); } };
    work("JOB002.TXT", 8, 7); run("RUNNING.TXT");
    expect(!has("perfect02"), "failed day is not perfect");
    work("JOB002.TXT", 8, 8);
    expect(!has("perfect02"), "not before the month ends");
    run("RUNNING.TXT");
    expect(has("perfect02"), "perfect month");
    work("JOB011.TXT", 8, 8); work("JOB011.TXT", 8, 2); run("RUNNING.TXT");
    expect(has("perfect11"), "same job straight after");
    work("JOB006.TXT", 0, 0); run("RUNNING.TXT");
    expect(!has("perfect06"), "turned away is not perfect");
    // festivals
    v["ENTRY_YUSHO"] = 4; run("SSARTS.TXT"); run("SSALEND.TXT");
    expect(!has("winart"), "another artist won");
    v["ENTRY_YUSHO"] = 1; run("SSCOOK.TXT"); expect(!has("wincook"), "no spoiler"); run("SSALEND.TXT");
    expect(has("wincook"), "cooking won");
    v["SHO_ENTRY_TOTAL"] = 3; v["SEQ_PLAYER[3]"] = 1; run("SSDANC.TXT"); run("SSALEND.TXT");
    expect(has("windance"), "dance won");
    v["CMN_VICTORY1"] = 14; run("SSBFIN.TXT"); run("SSALEND.TXT"); expect(!has("winbattle"), "lost the final");
    v["CMN_VICTORY1"] = 1; run("SSBFIN.TXT"); run("SSALEND.TXT"); expect(has("winbattle"), "won the final");
    // the fortune teller works an ending out, but does not play it
    run("EVNT005.TXT"); run("EECALC.TXT"); run("EVNT005.TXT"); run("MAINLOOP.TXT");
    expect(t.earnedCount(0) == 0, "fortune teller gives no ending");
    // counters, including combined ones
    for (int i = 1; i <= 8; ++i) v["RUN_OSHIRO[" + std::to_string(i) + "]"] = 1;
    for (int i = 0; i < 120; ++i) run("MAINLOOP.TXT"); // looked at every so often expect(has("castle8") && !has("castle9") && !has("castleall"), "eight of nine");
    v["RUN_OSHIRO[9]"] = 2; v["H_SENSHI"] = 399; v["E_ETC[20]"] = 2;
    run("SHOP.TXT"); run("MAINLOOP.TXT"); expect(has("castleall") && has("repsenshi300") && !has("repsenshi400") && has("outlaw2"), "counters");
    // the real ending
    for (const char* p : {"EECALC.TXT", "EEGIRL.TXT", "EEWORK.TXT", "EEWK46.TXT"}) run(p);
    expect(!has("career46"), "not before the ending is shown");
    for (const char* p : {"EEWEDD.TXT", "EEWE05.TXT", "EEALLE.TXT"}) run(p);
    expect(has("career46") && has("wedding5") && has("age18") && t.earnedCount(0) == 2, "ending and wedding");
    const int total = t.earnedCount();
    N3dsAwardTracker again;
    again.open(file);
    expect(again.earnedCount() == total && again.earned(indexOf("career46")), "kept on the card");
    // an old save: everything it already shows is given at once
    expect(again.update("MAINLOOP.TXT", read).empty(), "nothing twice");
    std::remove(file.c_str());
    for (int i = 0; i < n3dsAwardCount(); ++i) { // every rule can be met
        N3dsAwardTracker one;
        one.open("");
        std::map<std::string, int> w;
        const auto get = [&](const std::string& n) { const auto f = w.find(n); return f == w.end() ? 0 : f->second; };
        one.update("MAINLOOP.TXT", get);
        const std::string rule = n3dsAward(i).rule;
        char program[16] = "MAINLOOP.TXT";
        const int number = rule.find(' ') == std::string::npos ? 0 : std::atoi(rule.c_str() + rule.find(' '));
        if (rule.find(">=") != std::string::npos) {
            for (std::size_t at = 0; at < rule.size();) {
                const auto mark = rule.find(">=", at), end = std::min(rule.find('&', at), rule.size());
                w[rule.substr(at, mark - at)] = std::atoi(rule.c_str() + mark + 2);
                at = end + 1;
            }
        } else if (rule[0] == 'c') std::snprintf(program, sizeof program, "EEWK%02d.TXT", number ? number : 1);
        else if (rule.compare(0, 2, "we") == 0) std::snprintf(program, sizeof program, "EEWE%02d.TXT", number);
        else if (rule[0] == 'p') { std::snprintf(program, sizeof program, "JOB%03d.TXT", number); w["WORK_DAYS"] = w["SUCCESS_DAYS"] = 8; }
        else { w["CMN_VICTORY1"] = w["ENTRY_YUSHO"] = w["SEQ_PLAYER[0]"] = 1;
               std::snprintf(program, sizeof program, "%s", rule == "win BATTLE" ? "SSBFIN.TXT" : rule == "win ART" ? "SSARTS.TXT" : rule == "win DANCE" ? "SSDANC.TXT" : "SSCOOK.TXT"); }
        one.update("OTHER.TXT", get);
        one.update(program, get);
        one.update("OTHER.TXT", get);
        expect(one.earned(i), std::string("reachable: ") + n3dsAward(i).id);
    }
}
static void awardPages(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    std::ofstream("awards-page.txt") << "career01\ncareer03\nwedding1\n";
    n3dsAwardsOpen("awards-page.txt");
    std::remove("awards-page.txt");
    pm2::PM2GameStateView view;
    view.pendingInput = pm2::PendingInputKind::MainMenu;
    pm2::HostScreenContext context;
    context.beginRetailSession();
    const auto menu = n3dsReadMenu(view, context, kView, 0, false);
    n3dsShowMenu(menu, glyphs);
    expect(!n3dsMenuPress(220, 225).valid, "open the list");
    n3dsMenuRelease(); save(out, "groups");
    expect(!n3dsMenuPress(60, 40).valid, "open endings");
    n3dsMenuRelease(); save(out, "endings");
    for (int i = 0; i < 20; ++i) expect(!n3dsMenuPress(178, 225).valid, "turn pages");
    n3dsMenuRelease(); save(out, "endings2");
    for (int i = 0; i < 20; ++i) expect(!n3dsMenuPress(142, 225).valid, "and back");
    expect(!n3dsMenuPress(250, 225).valid && !n3dsMenuPress(250, 225).valid, "close");
    expect(n3dsMenuPress(160, 90).valid, "menu is back");
    n3dsMenuRelease();
    n3dsAwardsShow(0);
    bool changed = false;
    const auto* banner = n3dsBannerPicture(changed);
    expect(banner && changed && n3dsTakeChime() && !n3dsTakeChime(), "banner and one chime");
    expect(n3dsBannerPicture(changed) && !changed, "banner stays");
    if (!out.empty()) {
        std::ofstream file(out + "/banner.ppm", std::ios::binary);
        file << "P6 " << kBannerW << ' ' << kBannerH << " 255\n";
        for (int i = 0; i < kBannerW * kBannerH; ++i) file.write(reinterpret_cast<const char*>(banner + i * 4), 3);
    }
}

// Saving and loading with the game's own published script, by tapping only.
static void saveGame(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    namespace fs = std::filesystem;
    const fs::path source = fs::path(__FILE__).parent_path().parent_path() / "PM2/KOSOTEXT/SCNSYUGO.TXT";
    if (!fs::exists(source)) return;
    const fs::path root = "n3ds-save-test";
    fs::remove_all(root);
    fs::create_directories(root);
    fs::copy_file(source, root / "SCNSYUGO.TXT");
    std::ofstream(root / "LIBINDEX.DIR", std::ios::binary) << "$FS\r\nOPENPT*A  a\r\n*         a\r\n";
    std::ofstream(root / "NAMEFILE.EMS");
    std::ofstream(root / "MAINLOOP.TXT", std::ios::binary)
        << "PARC(1,\"DSKTOOL.COM\",1,0)\r\n.C1=1\r\nVAL_YEAR=1210\r\nVAL_MONTH=4\r\nVAL_DAY=2\r\nVAL_WEEK=3\r\n"
           "P_SYUGOSEI=0\r\nP_NENREI=10\r\nLOAD(\"SCNSYUGO\")\r\n";
    pm2::RetailSession retail(root);
    retail.session().setInteractive(true);
    retail.session().runtime();
    retail.session().start("MAINLOOP.TXT");
    retail.enterRetailPresentation();
    pm2::ShellState shell;
    std::uint64_t tick = 0;
    (void)retail.advanceAt(tick);
    const auto show = [&] {
        n3dsShowMenu(&retail, shell.ui_focus_semantic_id, kView, glyphs);
        return n3dsReadMenu(retail.view(), retail.screenContext(), kView, -1, false);
    };
    // Let the script run; dismiss its talk, but stop at anything with buttons.
    const auto settle = [&](const char* where) {
        for (int i = 0; i < 20000; ++i) {
            pm2::sync_shell_to_retail(shell, retail.view(), retail.screenContext());
            show();
            if (n3dsMenuVisible()) return show();
            if (retail.view().pendingHostWait == pm2::PendingHostWaitKind::UserAck)
                (void)retail.acknowledgeUserWait(retail.screenContext().generation);
            (void)retail.advanceAt(++tick);
        }
        throw std::runtime_error(std::string("stuck before ") + where + " at " + retail.view().pendingNative +
                                 " " + retail.view().pendingReason);
    };
    const auto tap = [&](int x, int y) {
        const auto click = n3dsMenuPress(x, y);
        n3dsMenuRelease();
        expect(click.valid, "tap does something");
        if (click.right) (void)retail.submitSelectionAt(-1, ++tick);
        else expect(pm2::route_retail_ui_pointer_at(shell, retail, click.x - kView.x, click.y - kView.y, ++tick), "engine takes the tap");
    };
    const auto choose = [&](std::size_t item) { // find the button that stands for this choice
        const auto wanted = show().items.at(item);
        for (int y = 30; y < 205; y += 4) for (int x = 10; x < 316; x += 8) {
            const auto click = n3dsMenuPress(x, y);
            n3dsMenuRelease();
            if (click.valid && click.x == wanted.frameX && click.y == wanted.frameY) return tap(x, y);
        }
        throw std::runtime_error("no button for choice " + std::to_string(item));
    };
    const auto slot = [&](int n) { choose(n - 1); };
    const auto isEnglish = [&](const N3dsMenu& m, const char* text) {
        expect(!m.items.empty() && m.items[0].english.find(text) != std::string::npos,
               std::string("expected ") + text + ", got " + (m.items.empty() ? "no menu" : m.items[0].english + " / " + m.question)); };
    isEnglish(settle("guardian menu"), "Save game");
    choose(0);
    auto menu = settle("save list");
    expect(menu.slots && menu.items.size() == 10 && menu.canGoBack, "ten slots");
    expect(menu.items[2].english.empty(), "slot 3 starts empty");
    save(out, "saves1");
    slot(3);
    menu = settle("save question");
    isEnglish(menu, "Save game");
    expect(menu.question == "Save in slot 3?", "question: " + menu.question);
    save(out, "save-ask");
    choose(0);
    menu = settle("saved");
    isEnglish(menu, "Saved in slot 3.");
    save(out, "saved");
    tap(160, 110);
    isEnglish(settle("guardian menu again"), "Save game");
    choose(0);
    menu = settle("save list again");
    expect(menu.items[2].english.find("2 Apr 1210") != std::string::npos, "slot 3: " + menu.items[2].english);
    slot(3);
    menu = settle("replace question");
    expect(menu.question == "Slot 3 has a save. Replace it?", "question: " + menu.question);
    choose(1); // never mind
    expect(settle("save list once more").slots, "back to the list");
    tap(250, 225); // Back
    isEnglish(settle("guardian menu third"), "Save game");
    choose(1); // load
    menu = settle("load list");
    expect(menu.slots, "load list");
    save(out, "loads");
    slot(5);
    menu = settle("empty slot");
    isEnglish(menu, "That slot is empty.");
    save(out, "empty-slot");
    tap(160, 110);
    expect(settle("load list again").slots, "list after empty slot");
    slot(3);
    menu = settle("load question");
    expect(menu.question == "Load slot 3?", "question: " + menu.question);
    n3dsShowMenu({}, glyphs);
    fs::remove_all(root);
}

// "Skip opening" on a made-up opening with every kind of wait.
static void skipOpening(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    namespace fs = std::filesystem;
    const fs::path root = "n3ds-skip-test";
    for (const bool sync : {false, true}) {
        fs::remove_all(root);
        fs::create_directories(root);
        std::ofstream(root / "LIBINDEX.DIR", std::ios::binary) << "$FS\r\nOPENPT*A  a\r\n*         a\r\n";
        std::ofstream(root / "NAMEFILE.EMS");
        std::ofstream(root / "OPENING.TXT", std::ios::binary)
            << "TIMER1(600)\r\nWAIT1\r\nTIMER2(600)\r\nWAIT2\r\nTXLC(1,4,290,0)\r\nTXOPEN(1)\r\n" "\x82\xa8\x82\xcd\x82\xe6\x82\xa4\x82\xb2\x82\xb4\x82\xa2\x82\xdc\x82\xb7\x81\x44" "\r\n@P\r\nTXCLOSE(1)\r\n"
               "TIMER1(900)\r\nPARC(4)\r\nTIMER1(900)\r\nWAIT1\r\nLOAD(\"MAINEVNT\")\r\n";
        std::ofstream(root / "MAINLOOP.TXT") << "RET\r\n";
        std::ofstream(root / "MAINEVNT.TXT", std::ios::binary) << "*ASK\r\nSLCTX(\"yes,no\")\r\nGOTO ASK\r\n";
        pm2::RetailSession retail(root);
        if (sync) retail.enableOpeningPresentationSync();
        retail.session().setInteractive(true);
        retail.session().start("OPENING.TXT");
        retail.enterRetailPresentation();
        (void)retail.advanceAt(1);
        n3dsShowMenu(&retail, -1, kView, glyphs);
        expect(!n3dsMenuVisible() && n3dsMenuCovers(160, 230), "skip button under the picture");
        expect(!n3dsMenuCovers(160, 120), "the picture stays tappable");
        expect(!n3dsSkipOpening(retail, 2), "nothing is skipped unasked");
        for (std::uint64_t t = 2; t < 30; ++t) { retail.notifyFramePresented(); (void)retail.pumpFrameAt(t); }
        expect(retail.view().currentProgram == "OPENING.TXT", "the opening waits");
        if (sync) save(out, "skip");
        expect(!n3dsMenuPress(160, 230).valid, "no click on the picture");
        n3dsMenuRelease();
        std::uint64_t t = 30;
        for (; t < 60 && n3dsSkipOpening(retail, t); ++t) {}
        for (int i = 0; i < 5; ++i) { retail.notifyFramePresented(); (void)retail.pumpFrameAt(++t); }
        expect(retail.view().currentProgram == "MAINEVNT.TXT", "opening over, at " + retail.view().currentProgram + " " + retail.view().pendingReason);
        n3dsShowMenu(&retail, -1, kView, glyphs);
        expect(n3dsMenuVisible(), "the next choice has its buttons");
    }
    n3dsShowMenu({}, glyphs);
    fs::remove_all(root);
}

static void story(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    const std::string olive = "\x83\x49\x83\x8a\x83\x75", oil = "\x83\x49\x83\x43\x83\x8b";
    const auto is = [&](const std::string& japanese, const std::string& english) {
        const auto got = n3dsStoryFor(japanese, olive, oil);
        expect(got == english, "story: wanted " + english + ", got " + got); };
    is("\x83\x49\x83\x8a\x83\x75\x82\xcd\x8d\xa1\x93\xfa\x82\xa9\x82\xe7\x81\x43", "Oribu starts work today:");
    // Names made of signs only.
    expect(n3dsStoryFor("\x82\xb5\x82\xa9\x82\xb5\x81\x43\x81\x49\x82\xcc\x8e\x70\x82\xaa\x8c\xa9\x82\xa6\x82\xc8\x82\xa2\x81\x45\x81\x45\x81\x45", "\x81\x49", oil) == "But your daughter is nowhere to be seen...", "a name of one sign");
    expect(n3dsStoryFor("\x82\xb5\x82\xa9\x82\xb5\x81\x43\x81\x45\x82\xcc\x8e\x70\x82\xaa\x8c\xa9\x82\xa6\x82\xc8\x82\xa2\x81\x45\x81\x45\x81\x45", "\x81\x45", oil) == "But your daughter is nowhere to be seen...", "a name of one dot");
    is("\x81\x75\x83\x49\x83\x8a\x83\x75\x82\xcd\x8f\xab\x97\x88\x81\x43\x89\xe6\x89\xc6\x82\xc9\x82\xc8\x82\xe9\x82\xc6\x8f\x6f\x82\xbd\x82\xbc\x82\xe6\x81\x76", "\"Oribu will one day become a painter. So it is written.\"");
    is("\x96\xbb\x89\xa4\x90\xaf\x90\x5f\x83\x6e\x81\x5b\x83\x66\x83\x58", "Hades");
    is("\x83\x49\x83\x8a\x83\x75\x82\xcc\x8e\x70\x82\xaa\x8c\xa9\x82\xa6\x82\xc8\x82\xa2\x81\x45\x81\x45\x81\x45", "");
    is("\x82\xb5\x82\xa9\x82\xb5\x81\x43\x83\x49\x83\x8a\x83\x75\x82\xcc\x8e\x70\x82\xaa\x8c\xa9\x82\xa6\x82\xc8\x82\xa2\x81\x45\x81\x45\x81\x45", "But Oribu is nowhere to be seen...");
    is("\x81\x75\x83\x49\x83\x43\x83\x8b\x82\xe6\x81\x43\x89\xce\x90\xaf\x90\x5f\x83\x7d\x81\x5b\x83\x59\x82\xcc\x97\xcd\x82\xc9\x82\xa9\x82\xaf\x82\xc4\x81\x43\x82\xbb\x82\xc8\x82\xbd\x82\xcc\x96\xba\x83\x49\x83\x8a\x83\x75\x82\xcc\x8b\x4c\x98\x5e\x82\xf0\x8e\x63\x82\xb7\x82\xb1\x82\xc6\x82\xf0\x8b\x96\x82\xbb\x82\xa4\x81\x76", "\"Oiru, by the power of Mars, I shall allow the record of your daughter Oribu to be kept.\"");
    is("\x81\x75\x92\x55\x93\xdf\x97\x6c\x81\x43\x82\xa8\x82\xcd\x82\xe6\x82\xa4\x82\xb2\x82\xb4\x82\xa2\x82\xdc\x82\xb7\x81\x44\x8e\xb7\x8e\x96\x82\xcc\x83\x4c\x83\x85\x81\x5b\x83\x75\x82\xdf\x82\xc9\x82\xb2\x82\xb4\x82\xa2\x82\xdc\x82\xb7\x81\x76", "\"Good morning, sir. I am Cube, your butler.\"");
    is("\x92\x6d\x94\x5c\x82\xaa\x20\x31\x32\x8f\xe3\x82\xaa\x82\xc1\x82\xbd\x81\x49", "Intelligence went up by 12.");
    is("\x8a\xb4\x8e\xf3\x90\xab\x82\xaa\x82\x54\x82\x4f\x8f\xe3\x82\xaa\x82\xc1\x82\xbd\x81\x44", "Sensitivity went up by 50.");
    is("\x82\xc7\x82\xa4\x82\xe2\x82\xe7\x8f\x9f\x8e\xe8\x82\xc9\x81\x75\x93\xba\x82\xcc\x8c\x95\x81\x76\x82\xf0\x94\x83\x82\xc1\x82\xc4\x82\xab\x82\xbd\x82\xe6\x82\xa4\x82\xc5\x82\xb7\x81\x44", "It seems she bought \"Bronze Sword\" without asking.");
    is("\x8f\x8a\x8e\x9d\x8b\xe0\x82\xaa\x33\x30\x30\x82\x66\x91\x9d\x82\xa6\x82\xdc\x82\xb5\x82\xbd\x81\x44", "You received 300G.");
    is("\x82\xca", "");
    // The pages after the last birthday are written in pieces.
    expect(n3dsLetterFor("\x83\x49\x83\x43\x83\x8b\x82\xcc\x96\xba\x81\x45\x83\x49\x83\x8a\x83\x75\x82\xe0\x82\x50\x82\x57\x8d\xce\x82\xc6\x82\xc8\x82\xe8\x81\x43\x90\xac\x90\x6c\x82\xcc\x8e\x9e\x82\xf0\x0d\x0a\x8c\x7d\x82\xa6\x82\xbd\x81\x44", olive, oil, false) == "Oiru's daughter Oribu is 18 now. The time has come for her to be a grown-up.", "letter: first page");
    expect(n3dsLetterFor("\x96\x82\x96\x40\x82\xcc\x8f\x43\x8d\x73\x82\xf0\x82\xb5\x82\xbd\x82\xb1\x82\xc6\x82\xaa\x82\xdc\x82\xc1\x82\xb3\x82\xab\x82\xc9\x95\x82\x82\xa9\x82\xd1\x82\xdc\x82\xb7\x81\x44\x82\xc2\x82\xe7\x82\xa2\x82\xb1\x82\xc6\x82\xe0\x82\xa0\x82\xc1\x82\xbd\x82\xaf\x82\xc7\x81\x43\x8d\xa1\x82\xc5\x82\xcd\x8a\x79\x82\xb5\x82\xa2\x8e\x76\x82\xa2\x8f\x6f\x82\xc5\x82\xb7\x81\x44", olive, oil, false) == "practicing magic is the first thing that comes to mind. It was hard at times, but now it's a happy memory.", "letter: a piece with a name in it");
    expect(n3dsLetterFor("\x90\x67\x92\xb7\x20\x31\x36\x30\x2e\x31\x63\x6d\x81\x40\x91\xcc\x8f\x64\x20\x20\x35\x30\x2e\x32\x6b\x67\x0d\x0a\x91\xcc\x97\xcd\x81\x64\x81\x64\x20\x31\x32\x33", olive, oil, true) == "Height 160.1cm Weight 50.2kg\nConstitution 123", "letter: the results");
    namespace fs = std::filesystem;
    const fs::path root = "n3ds-story-test";
    fs::remove_all(root);
    fs::create_directories(root);
    std::ofstream(root / "LIBINDEX.DIR", std::ios::binary) << "$FS\r\nOPENPT*A  a\r\n*         a\r\n";
    std::ofstream(root / "NAMEFILE.EMS");
    std::ofstream(root / "MAINLOOP.TXT", std::ios::binary) << "\x46\x4c\x41\x47\x5f\x54\x49\x4d\x45\x52\x31\x3d\x31\x0d\x0a\x57\x41\x49\x54\x5f\x54\x49\x4d\x45\x52\x31\x3d\x32\x0d\x0a\x54\x58\x4c\x43\x28\x31\x2c\x34\x2c\x32\x39\x30\x2c\x30\x29\x0d\x0a\x54\x58\x4f\x50\x45\x4e\x28\x31\x29\x0d\x0a\x82\xb5\x82\xa9\x82\xb5\x81\x43\x97\xbf\x97\x9d\x89\xae\x82\xcc\x8e\x70\x82\xaa\x8c\xa9\x82\xa6\x82\xc8\x82\xa2\x81\x45\x81\x45\x81\x45\x0d\x0a\x8d\xa1\x93\xfa\x82\xcd\x96\xb3\x8e\x96\x8e\xf6\x8b\xc6\x82\xf0\x8f\x49\x82\xa6\x82\xbd\x81\x44\x0d\x0a\x40\x50\x0d\x0a\x40\x43\x0d\x0a\x82\xc7\x82\xcc\x82\xe6\x82\xa4\x82\xc8\x8b\x78\x82\xdd\x82\xf0\x97\x5e\x82\xa6\x82\xdc\x82\xb7\x82\xa9\x81\x48\x0d\x0a\x53\x4c\x43\x54\x58\x28\x22\x82\xcd\x82\xa2\x2c\x82\xa2\x82\xa2\x82\xa6\x22\x29\x0d\x0a";
    n3dsStoryNotesOpen((root / "story.txt").string());
    for (const bool instant : {false, true}) {
        pm2::RetailSession retail(root);
        retail.session().setInteractive(true);
        retail.session().setInstantText(instant);
        retail.session().start("MAINLOOP.TXT");
        retail.enterRetailPresentation();
        int pictures = 0;
        for (std::uint64_t t = 1; retail.view().pendingHostWait != pm2::PendingHostWaitKind::UserAck; ++t, ++pictures) {
            expect(t < 4000, "story stuck: " + retail.view().pendingNative + " " + retail.view().pendingReason);
            (void)(t == 1 ? retail.advanceAt(t) : retail.pumpFrameAt(t));
        }
        expect(instant ? pictures < 6 : pictures > 20, "typing took " + std::to_string(pictures) + " pictures");
        n3dsShowMenu(&retail, -1, kView, glyphs);
        expect(!n3dsMenuVisible() && !n3dsMenuCovers(160, 200), "taps still go to the game");
        const std::uint8_t* pixels = nullptr;
        n3dsMenuPicture(pixels);
        expect(n3dsOverlayTop() < 225, "English on show");
        save(out, "story");
        (void)retail.acknowledgeUserWait(retail.screenContext().generation);
        for (std::uint64_t t = 5000; t < 5400 && retail.view().pendingInput == pm2::PendingInputKind::None; ++t) (void)retail.pumpFrameAt(t), (void)retail.advanceAt(t);
        n3dsShowMenu(&retail, -1, kView, glyphs);
        expect(n3dsMenuVisible(), "answers");
        save(out, "asked");
    }
    n3dsStoryNotesSave();
    std::ifstream notes(root / "story.txt", std::ios::binary);
    const std::string noted((std::istreambuf_iterator<char>(notes)), {});
    expect(std::count(noted.begin(), noted.end(), '\n') == 1 && noted.rfind("MAINLOOP.TXT\t", 0) == 0, "one new line noted: " + noted);
    notes.close();
    n3dsStoryNotesOpen("");
    n3dsShowMenu({}, glyphs);
    fs::remove_all(root);
}

// The quick picture must be exactly the engine's own, whatever changes.
static void pictures(const pm2::Pc98GlyphAtlas* glyphs) {
    std::mt19937 random(7);
    const auto pick = [&](int n) { return static_cast<int>(random() % n); };
    pm2::PM2GameStateView view;
    view.background.active = true;
    view.background.indexedPixels.resize(640 * 400);
    view.background.alpha.assign(640 * 400, 255);
    for (auto& p : view.background.indexedPixels) p = pick(16);
    view.palette.committedDisplay = pm2::pc98ResidentPaletteBank()[0];
    view.palette.committedDisplay.active = true;
    pm2::HostScreenContext context;
    context.beginRetailSession();
    const pm2::PM2Renderer engine(pm2::Pc98HostLayout::retail640x480(), glyphs, nullptr);
    N3dsFrame quick;
    pm2::Image shown, before;
    int composed = 0, over = -1;
    for (int step = 0; step < 400; ++step) {
        const int what = pick(9);
        if (what < 3) for (int i = 0, at = pick(640 * 390); i < 1000; ++i) view.background.indexedPixels[at + i] = pick(16);
        else if (what == 3) view.palette.committedDisplay = pm2::pc98ResidentPaletteBank()[pick(14)], view.palette.committedDisplay.active = true;
        else if (what == 4) {
            view.pendingInput = pick(2) ? pm2::PendingInputKind::Dialog : pm2::PendingInputKind::None;
            view.pendingNative = "SLCT";
            view.pendingOptions = {"AAAA", "BBBBBB", "CC"};
            view.pendingOptionCount = 3;
            view.sourceSelectorOrigin = pm2::Pc98Anchor{4 + pick(20), 40 + pick(100), pm2::Pc98CoordinateDomain::Selector};
            view.sourceSelectorTextRasterized = true;
            view.sourceSelectorFocusLive = pick(3) == 0;
        } else if (what == 5) view.pendingSelection = pick(4) - 1;
        pm2::Image right;
        std::string error;
        expect(engine.render(context, pm2::SceneId::RetailBoot, &view, right, error), "engine picture " + error);
        const bool reused = quick.reuse(context, pm2::SceneId::RetailBoot, view, view.pendingSelection, true, shown);
        if (!reused) { shown = right; quick.keep(view, shown); ++composed; }
        expect(shown.pixels == right.pixels, "same picture at step " + std::to_string(step));
        // Lines outside changed() must be as they were, pointer and all.
        over = pick(3) ? pick(460) : -1;
        if (over >= 0) {
            for (int i = 0; i < 2560 * std::min(34, 480 - over); ++i) shown.pixels[over * 2560 + i] = pick(256);
            quick.drawnOver(over, 34);
        }
        if (!before.pixels.empty())
            for (int row = 0; row < 480; ++row)
                if (row < quick.changed().first || row >= quick.changed().second)
                    expect(std::equal(shown.pixels.begin() + row * 2560, shown.pixels.begin() + row * 2560 + 2560,
                                      before.pixels.begin() + row * 2560), "line " + std::to_string(row) + " changed unsaid");
        before = shown;
    }
    expect(composed < 250, "most pictures are quick: " + std::to_string(composed));
    view.pendingInput = pm2::PendingInputKind::None;
    std::string error;
    const auto time = [&](auto work) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 200; ++i) work();
        return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 200;
    };
    const double slow = time([&] { auto copy = view; (void)engine.render(context, pm2::SceneId::RetailBoot, &copy, shown, error); before = shown; });
    const double still = time([&] { (void)quick.reuse(context, pm2::SceneId::RetailBoot, view, -1, true, shown); });
    const double fade = time([&] { view.palette.committedDisplay = pm2::pc98ResidentPaletteBank()[pick(14)]; view.palette.committedDisplay.active = true;
                                   (void)quick.reuse(context, pm2::SceneId::RetailBoot, view, -1, true, shown); });
    std::cout << "picture: engine " << slow << " us, nothing new " << still << " us, all new " << fade << " us\n";
}

// The press that picks a choice must not dismiss the message that follows.
static void freshTap() {
    namespace fs = std::filesystem;
    const fs::path root = "n3ds-tap-test";
    fs::remove_all(root);
    fs::create_directories(root);
    std::ofstream(root / "LIBINDEX.DIR", std::ios::binary) << "$FS\r\nOPENPT*A  a\r\n*         a\r\n";
    std::ofstream(root / "NAMEFILE.EMS");
    std::ofstream(root / "MAINLOOP.TXT", std::ios::binary)
        << "FLAG_TIMER1=1\r\nWAIT_TIMER1=2\r\nTXLC(1,4,290,0)\r\nSLCTX(\"yes,no\")\r\nTXOPEN(1)\r\n\x82\xa0\x82\xa0\r\n@P\r\n@C\r\n\x82\xa2\x82\xa2\r\n@P\r\n@C\r\n\x82\xa4\x82\xa4\r\n@P\r\n";
    pm2::RetailSession retail(root);
    retail.session().setInteractive(true);
    retail.session().setInstantText(true);
    retail.session().start("MAINLOOP.TXT");
    retail.enterRetailPresentation();
    std::uint64_t t = 1;
    (void)retail.advanceAt(t);
    const auto frames = [&](int n) { while (n--) { (void)retail.pumpFrameAt(++t); } };
    const auto text = [&] { return retail.view().text.wids[1].text.substr(0, 2); };
    frames(5);
    (void)retail.setHostMouseButtonsAt(true, false, ++t);
    (void)retail.submitSelectionAt(0, t);
    frames(20);
    t += 400; // a slow save, and the finger is still down
    frames(20);
    expect(text() == "\x82\xa0", "first message stays while the finger is down");
    (void)retail.setHostMouseButtonsAt(false, false, ++t);
    frames(200);
    expect(text() == "\x82\xa0", "and after it lifts");
    (void)retail.setHostMouseButtonsAt(true, false, ++t);
    frames(3);
    (void)retail.setHostMouseButtonsAt(false, false, ++t);
    frames(200);
    expect(text() == "\x82\xa2", "one tap, one message");
    (void)retail.setHostMouseButtonsAt(true, false, ++t);
    (void)retail.setHostMouseButtonsAt(false, false, ++t); // the shortest tap
    frames(200);
    expect(text() == "\x82\xa4", "a very short tap counts");
    fs::remove_all(root);
}

static void voice(const pm2::Pc98GlyphAtlas* glyphs, const std::string& out) {
    n3dsVoiceSwitch();
    n3dsShowMenu(N3dsMenu{}, glyphs);
    n3dsVoiceSay({"-"}, VoiceWhen::Now);
    pm2::PM2GameStateView view;
    view.pendingInput = pm2::PendingInputKind::MainMenu;
    pm2::HostScreenContext context;
    context.beginRetailSession();
    n3dsShowMenu(n3dsReadMenu(view, context, kView, 0, false), glyphs);
    expect(n3dsVoiceLastSaid() == "\x83\x81\x83\x43\x83\x93\x83\x81\x83\x6a\x83\x85\x81\x5b", "the main menu is announced");
    expect(!n3dsMenuPress(60, 40).valid && n3dsVoiceLastSaid() == "\x83\x58\x83\x50\x83\x57\x83\x85\x81\x5b\x83\x8b", "the first tap reads");
    n3dsMenuRelease(); save(out, "voice-armed");
    expect(!n3dsMenuPress(160, 40).valid && n3dsVoiceLastSaid() == "\x83\x58\x83\x65\x81\x5b\x83\x5e\x83\x58", "another button is read");
    n3dsMenuRelease();
    expect(n3dsMenuPress(160, 40).valid, "the second tap chooses");
    n3dsMenuRelease();
    n3dsShowMenu(n3dsReadMenu(view, context, kView, 1, false), glyphs); // the click moved the focus
    expect(n3dsVoiceLastSaid() == "\x83\x58\x83\x65\x81\x5b\x83\x5e\x83\x58", "said once");
    n3dsShowMenu(n3dsReadMenu(view, context, kView, 7, false), glyphs);
    expect(n3dsVoiceLastSaid() == "\x8e\x9d\x82\xbf\x95\xa8", "the D-pad reads too");
    N3dsMenu story;
    story.story = "x"; story.said = {"A"};
    n3dsShowMenu(story, glyphs);
    expect(n3dsVoiceLastSaid() == "A", "story");
    story.said = {"A", "B"};
    n3dsShowMenu(story, glyphs);
    expect(n3dsVoiceLastSaid() == "A|B", "a second line waits for the first");
    story.said = {"C"};
    n3dsShowMenu(story, glyphs);
    expect(n3dsVoiceLastSaid() == "C", "the next page does not");
    n3dsShowMenu(n3dsReadMenu(view, context, kView, 0, false), glyphs);
    expect(!n3dsMenuPress(270, 10).valid && !n3dsVoiceOn(), "the voice button");
    n3dsMenuRelease(); save(out, "voice-off");
    expect(n3dsMenuPress(60, 40).valid, "one tap without the voice");
    n3dsMenuRelease();
    n3dsShowMenu(N3dsMenu{}, glyphs);
    expect(n3dsVoiceKey("\x81\x75\x82\xcd\x82\xa2\x81\x44\x81\x76") == n3dsVoiceKey("\x82\xcd\x82\xa2") &&
           n3dsVoiceKey("\x82\xcd\x82\xa2") != n3dsVoiceKey("\x82\xa2\x82\xa2\x82\xa6"), "recordings: punctuation does not count");
}
int main(int argc, char** argv) {
    try {
        n3dsVoiceSwitch(); // one tap per button, until voice()
        pm2::Pc98GlyphAtlas glyphs;
        std::string error, out;
        if (argc > 2) { pm2::loadPc98JpnFontBmpFile(argv[1], glyphs, error); out = argv[2]; }
        const auto name = [&](const char* n) { return out.empty() ? out : out + "/" + n + ".ppm"; };
        {
            pm2::PM2GameStateView view;
            view.pendingInput = pm2::PendingInputKind::MainMenu;
            tapAll(view, 9, false, &glyphs, name("main"));
        }
        const auto choices = [&](std::vector<std::string> options, const char* native, bool back, const char* n) {
            pm2::PM2GameStateView view;
            view.pendingInput = pm2::PendingInputKind::Dialog;
            view.pendingNative = native;
            view.pendingOptions = std::move(options);
            view.pendingOptionCount = int(view.pendingOptions.size());
            tapAll(view, view.pendingOptions.size(), back, &glyphs, name(n));
        };
        choices({"\x83\x4a\x83\x89\x81\x5b", "\x94\x92\x8d\x95\x89\x74\x8f\xbb"}, "SLCTX", false, "color");
        choices({"\x96\xba\x82\xf0\x92\x62\x82\xa6\x82\xe9", "\x96\xba\x82\xf0\x93\xad\x82\xa9\x82\xb9\x82\xe9",
                 "\x95\x90\x8e\xd2\x8f\x43\x8d\x73\x82\xc9\x8f\x6f\x82\xb7",
                 "\x8b\x78\x82\xdd\x82\xf0\x82\xa0\x82\xb0\x82\xe9"}, "SLCT", true, "schedule");
        for (const int count : {1, 10, 15}) {
            pm2::PM2GameStateView view;
            view.pendingInput = pm2::PendingInputKind::Dialog;
            view.pendingNative = "ITEMSLCT";
            view.pendingItemSelectorType = count > 10 ? 3 : 2;
            view.item.cancelEnabled = true;
            const char* names[] = {"\x8e\xa9\x91\x52\x89\xc8\x8a\x77", "\x8e\x8d\x95\xb6", "\x90\x5f\x8a\x77",
                "\x8c\x52\x8a\x77", "\x8c\x95\x8f\x70", "\x8a\x69\x93\xac\x8f\x70", "\x96\x82\x96\x40",
                "\x97\xe7\x96\x40", "\x8a\x47\x89\xe6", "\x95\x91\x97\x78", "\x8d\xb6\x8a\xaf", "\x8e\xeb\x90\x6c",
                "\x95\xe6\x8e\xe7", "\x89\xc6\x92\xeb\x8b\xb3\x8e\x74", "\x8e\xf0\x8f\xea"};
            for (int i = 0; i < count; ++i) { view.pendingOptions.push_back(names[i]); view.pendingOptionGold.push_back(40); }
            view.pendingOptionCount = count;
            tapAll(view, count, true, &glyphs, name(count == 10 ? "lessons" : count == 15 ? "work" : "one"));
        }
        for (const auto* text : kNames)
            expect(!n3dsEnglishFor(text).empty(), std::string("no English for ") + text);
        for (const auto* text : kEffects) {
            expect(!n3dsEffectFor(text).empty(), std::string("no English effect for ") + text);
            expect(n3dsEffectFor(text).size() * 6 <= 146, "effect too wide: " + n3dsEffectFor(text));
        }
        shop(&glyphs, out);
        setup(&glyphs, out);
        saveGame(&glyphs, out);
        pictures(&glyphs);
        freshTap();
        skipOpening(&glyphs, out);
        story(&glyphs, out);
        awards();
        awardPages(&glyphs, out);
        for (const auto kind : {pm2::PendingInputKind::None, pm2::PendingInputKind::NewGameSetup,
                                pm2::PendingInputKind::SaveLoad, pm2::PendingInputKind::MushaField}) {
            pm2::PM2GameStateView view;
            view.pendingInput = kind;
            pm2::HostScreenContext context;
            context.beginRetailSession();
            expect(n3dsReadMenu(view, context, kView, -1, false).items.empty(), "no buttons elsewhere");
        }
        voice(&glyphs, out);
        std::cout << "menu buttons: " << checks << " checks passed\n";
    } catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; return 1; }
    return 0;
}
