#pragma once

#include <cstdint>
#include <string>
#include <vector>

uint64_t ParseXmlUint64(const std::string& xml, const std::string& tag, uint64_t fallback);
bool ParseJsonInt(const std::string& obj, const std::string& key, int* out);
bool ParseJsonString(const std::string& obj, const std::string& key, std::string* out);
std::vector<std::string> ExtractTopLevelObjectsInArrayAtKey(const std::string& json, const std::string& key);
uint64_t NowMs();
uint32_t RandomOrbColor(uint32_t max_orb_color);
/** Random battle board orb (elements 1-6, recovery 7, shield 8; no HP). */
uint32_t RandomBoardOrb();
std::string MonsterBattleKey(int floor, uint32_t x, uint32_t y);
