// GTA IV -> GTA V granular vehicle audio mapping + Dat151/Dat54 binding + JSON overrides.
#include "vehicle_map.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace gtav_audio {

namespace {

std::string ToUpper(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (unsigned char c : sv) out.push_back(static_cast<char>(std::toupper(c)));
  return out;
}

struct JsonCursor {
  const std::string& s;
  size_t p = 0;

  void SkipWs() {
    while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p]))) ++p;
  }
  bool Match(char ch) {
    SkipWs();
    if (p < s.size() && s[p] == ch) {
      ++p;
      return true;
    }
    return false;
  }
  bool ParseString(std::string& out) {
    SkipWs();
    if (p >= s.size() || s[p] != '"') return false;
    ++p;
    out.clear();
    while (p < s.size()) {
      char c = s[p++];
      if (c == '"') return true;
      if (c == '\\' && p < s.size()) {
        char esc = s[p++];
        if (esc == 'n') out.push_back('\n');
        else if (esc == 't') out.push_back('\t');
        else out.push_back(esc);
      } else {
        out.push_back(c);
      }
    }
    return false;
  }
  bool ParseBool(bool& out) {
    SkipWs();
    if (s.compare(p, 4, "true") == 0) {
      p += 4;
      out = true;
      return true;
    }
    if (s.compare(p, 5, "false") == 0) {
      p += 5;
      out = false;
      return true;
    }
    return false;
  }
  bool ParseFloat(float& out) {
    SkipWs();
    const char* start = s.c_str() + p;
    char* end = nullptr;
    const float v = std::strtof(start, &end);
    if (end == start) return false;
    p = static_cast<size_t>(end - s.c_str());
    out = v;
    return true;
  }
  bool SkipValue() {
    SkipWs();
    if (p >= s.size()) return false;
    if (s[p] == '"') {
      std::string dummy;
      return ParseString(dummy);
    }
    if (s[p] == '{' || s[p] == '[') {
      const char open = s[p++];
      const char close = (open == '{') ? '}' : ']';
      int depth = 1;
      while (p < s.size() && depth > 0) {
        if (s[p] == '"') {
          std::string dummy;
          if (!ParseString(dummy)) return false;
          continue;
        }
        if (s[p] == open) ++depth;
        else if (s[p] == close) --depth;
        ++p;
      }
      return depth == 0;
    }
    while (p < s.size() && s[p] != ',' && s[p] != '}' && s[p] != ']' &&
           !std::isspace(static_cast<unsigned char>(s[p]))) {
      ++p;
    }
    return true;
  }
};

}  // namespace

VehicleAudioMap::VehicleAudioMap() { LoadBuiltInDefaults(); }

float VehicleAudioMap::NormalizeRevs(float raw_revs, const VehicleAudioProfile& p) {
  if (!std::isfinite(raw_revs)) return 0.0f;
  const float span = std::max(0.10f, p.redline_revs - p.idle_revs);
  return std::clamp((raw_revs - p.idle_revs) / span, 0.0f, 1.0f);
}

int16_t VehicleAudioMap::AddOrUpdateProfile(const std::string& model_upper,
                                            VehicleAudioProfile prof) {
  auto it = model_to_id_.find(model_upper);
  if (it != model_to_id_.end()) {
    profiles_[size_t(it->second)] = std::move(prof);
    return it->second;
  }
  const int16_t id = static_cast<int16_t>(profiles_.size());
  profiles_.push_back(std::move(prof));
  model_to_id_[model_upper] = id;
  return id;
}

void VehicleAudioMap::LoadBuiltInDefaults() {
  profiles_.clear();
  model_to_id_.clear();
  rel_bound_count_ = 0;

  // Each entry carries both its GTA V Dat151 preset name (resolved automatically from
  // game.dat151.rel + sounds.dat54.rel when present) AND a direct .awc fallback!
  auto reg = [&](const char* model, const char* dat151, const char* fallback_awc,
                 bool turbo, bool pops, bool rear = false, float vol_db = 0.0f) {
    VehicleAudioProfile p;
    p.dat151_name = dat151 ? dat151 : "";
    p.awc_rel_path = std::string("banks/granular/") + fallback_awc;
    p.has_turbo = turbo;
    p.has_overrun_pops = pops;
    p.rear_engine = rear;
    p.volume_db = vol_db;
    AddOrUpdateProfile(model, std::move(p));
  };

  // Supercars & Exotics
  reg("INFERNUS", "infernus", "supercar_4_eur_v8.awc", false, true, true, 0.5f);
  reg("TURISMO", "cheetah", "supercar_2_eur_v8.awc", false, true, true, 0.5f);
  reg("COMET", "comet2", "supercar_1_eur_flat6.awc", true, true, true, 0.5f);
  reg("BANSHEE", "banshee", "supercar_8_us_v8.awc", false, true, false, 0.5f);
  reg("COQUETTE", "coquette", "supercar_7_us_v8.awc", false, true, false, 0.0f);
  reg("SUPERGT", "rapidgt", "supercar_3_eur_v8.awc", false, true, false, 0.0f);
  reg("SUPER", "rapidgt", "supercar_3_eur_v8.awc", false, true, false, 0.0f);
  reg("BULLET", "bullet", "supercar_6_eur_v8.awc", false, true, true, 0.5f);

  // Sports & Tuners
  reg("SULTANRS", "sultan", "sportscar_2_eur_5cyl.awc", true, true, false, 0.5f);
  reg("SULTAN", "sultan", "sports_saloon_3_pj_6cyl.awc", true, true, false, 0.0f);
  reg("FELTZER", "feltzer2", "sportscar_7_eur_v8.awc", true, true, false, 0.0f);
  reg("SENTINEL", "sentinel", "sportscar_5_eur_6_cyl.awc", false, true, false, 0.0f);
  reg("FUTO", "futo", "sportscar_3_eur_4_cyl.awc", true, true, false, 0.0f);
  reg("BLISTA", "blista2", "sportscar_1_eur_4cyl.awc", false, false, false, -0.5f);
  reg("URANUS", "penumbra", "sportscar_1_eur_4cyl.awc", true, true, false, 0.0f);
  reg("F620", "f620", "supercar_9_eur_v8.awc", false, true, false, 0.0f);
  reg("SCHAFTER2", "schafter2", "sportscar_8_eur_v6.awc", true, true, false, 0.0f);
  reg("SCHAFTER3", "schafter2", "sportscar_7_eur_v8.awc", false, true, false, 0.0f);
  reg("SUPERD", "superd", "saloon_7_us_v8.awc", true, false, false, 0.0f);
  reg("SUPERD2", "superd", "saloon_7_us_v8.awc", true, false, false, 0.0f);
  reg("SERRANO", "serrano", "suv_1_eur_v6.awc", false, false, false, -0.5f);

  // Muscle Cars
  reg("DUKES", "dukes", "muscle_car_2_us_v8.awc", false, true, false, 0.5f);
  reg("STALLION", "stalion", "musclecar_4_us_v8.awc", false, true, false, 0.5f);
  reg("SABREGT", "sabregt", "muscle_car_2_us_v8.awc", true, true, false, 0.5f);
  reg("SABRE", "sabregt", "muscle_car_2_us_v8.awc", false, true, false, 0.0f);
  reg("SABRE2", "buccaneer", "musclecar_4_us_v8.awc", false, true, false, 0.0f);
  reg("VIGERO", "vigero", "musclecar_3_us_v8.awc", false, true, false, 0.5f);
  reg("VIGERO2", "vigero", "musclecar_4_us_v8.awc", false, true, false, 0.0f);
  reg("RUINER", "ruiner", "musclecar_3_us_v8.awc", false, true, false, 0.0f);
  reg("BUCCANEER", "buccaneer", "musclecar_4_us_v8.awc", false, false, false, 0.0f);
  reg("BUCCNEER", "buccaneer", "musclecar_4_us_v8.awc", false, false, false, 0.0f);
  reg("FACTION", "sabregt", "muscle_car_2_us_v8.awc", true, false, false, 0.0f);
  reg("TAMPA", "tampa", "muscle_car_2_us_v8.awc", false, true, false, 0.0f);
  reg("MANANA", "manana", "musclecar_4_us_v8.awc", false, false, false, -0.5f);
  reg("PEYOTE", "peyote", "musclecar_4_us_v8.awc", false, false, false, -0.5f);
  reg("VIRGO", "buccaneer", "musclecar_4_us_v8.awc", false, false, false, -0.5f);
  reg("VOODOO", "voodoo2", "musclecar_4_us_v8.awc", false, false, false, -0.5f);
  reg("BUFFALO", "buffalo", "musclecar_3_us_v8.awc", false, true, false, 0.5f);

  // Police / Emergency / Taxis
  reg("POLICE", "police", "saloon_6_us_v8.awc", false, false, false, -0.5f);
  reg("POLICE2", "police2", "saloon_7_us_v8.awc", false, false, false, -0.5f);
  reg("POLICE3", "police3", "musclecar_3_us_v8.awc", false, true, false, 0.0f);
  reg("POLICE4", "police4", "saloon_7_us_v8.awc", false, false, false, -0.5f);
  reg("POLICEB", "policeb", "chopper_1.awc", false, true, false, 0.0f);
  reg("FBI", "fbi", "musclecar_3_us_v8.awc", false, true, false, 0.0f);
  reg("NOOSE", "police", "saloon_6_us_v8.awc", false, false, false, -0.5f);
  reg("POLPATRIOT", "fbi2", "suv_2_us_v8.awc", false, false, false, -0.5f);
  reg("POLPAT", "fbi2", "suv_2_us_v8.awc", false, false, false, -0.5f);
  reg("TAXI", "stanier", "saloon_7_us_v8.awc", false, false, false, -1.0f);
  reg("TAXI2", "stanier", "saloon_7_us_v8.awc", false, false, false, -1.0f);
  reg("CABBY", "minivan", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("ROM", "washington", "saloon_6_us_v8.awc", false, false, false, -0.5f);
  reg("ALBANY", "washington", "saloon_6_us_v8.awc", false, false, false, -0.5f);

  // Sedans / Coupes / Compacts
  reg("ADMIRAL", "washington", "saloon_7_us_v8.awc", false, false, false, -1.0f);
  reg("CHAVOS", "premier", "saloon_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("CHAV", "premier", "saloon_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("COGNOSCENTI", "cogcabrio", "saloon_8_eur_flat_6.awc", false, false, false, -0.5f);
  reg("COGNONTI", "cogcabrio", "saloon_8_eur_flat_6.awc", false, false, false, -0.5f);
  reg("DF8", "oracle2", "supercar_5_jp_v6.awc", false, false, false, -0.5f);
  reg("DILETTANTE", "dilettante", "saloon_3_jp_v6_hybrid.awc", false, false, false, -1.5f);
  reg("DILANTE", "dilettante", "saloon_3_jp_v6_hybrid.awc", false, false, false, -1.5f);
  reg("EMPEROR", "emperor", "saloon_6_us_v8.awc", false, false, false, -1.0f);
  reg("EMPEROR2", "emperor2", "saloon_6_us_v8.awc", false, true, false, -1.0f);
  reg("ESPERANTO", "emperor", "saloon_6_us_v8.awc", false, false, false, -1.0f);
  reg("ESPERNTO", "emperor", "saloon_6_us_v8.awc", false, false, false, -1.0f);
  reg("FEROCI", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("FEROCI2", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("FORTUNE", "fusilade", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("HAKUMAI", "blista", "hatchback_1_eur_4_cyl.awc", false, false, false, -1.0f);
  reg("INGOT", "ingot", "saloon_4_eur_4cyl.awc", false, false, false, -1.0f);
  reg("INTRUDER", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("INTRUD", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("LOKUS", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("MARBELLA", "emperor", "saloon_6_us_v8.awc", false, false, false, -1.0f);
  reg("MERIT", "stanier", "saloon_7_us_v8.awc", false, false, false, -1.0f);
  reg("ORACLE", "oracle2", "supercar_5_jp_v6.awc", false, false, false, -0.5f);
  reg("PEREN", "ingot", "saloon_4_eur_4cyl.awc", false, false, false, -1.0f);
  reg("PEREN2", "ingot", "saloon_4_eur_4cyl.awc", false, false, false, -1.0f);
  reg("PINNACLE", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("PINCLE", "intruder", "saloon_2_eur_v6.awc", false, false, false, -1.0f);
  reg("PMP600", "fugitive", "saloon_7_us_v8.awc", false, false, false, -0.5f);
  reg("PREMIER", "premier", "saloon_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("PRES", "fugitive", "saloon_7_us_v8.awc", false, false, false, -0.5f);
  reg("PRIMO", "primo", "saloon_4_eur_4cyl.awc", false, false, false, -1.0f);
  reg("SCHAFTER", "schafter2", "saloon_5_eur_flat_6.awc", false, false, false, -0.5f);
  reg("SOLAIR", "regina", "saloon_6_us_v8.awc", false, false, false, -1.0f);
  reg("STRATUM", "stratum", "sports_saloon_1_eur_4cyl.awc", true, false, false, -0.5f);
  reg("STRETCH", "stretch", "saloon_7_us_v8.awc", false, false, false, -1.0f);
  reg("VINCENT", "premier", "saloon_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("WASHINGTON", "washington", "saloon_6_us_v8.awc", false, false, false, -1.0f);
  reg("WILLARD", "primo", "saloon_4_eur_4cyl.awc", false, false, false, -1.0f);
  reg("WILARD", "primo", "saloon_4_eur_4cyl.awc", false, false, false, -1.0f);

  // SUVs, Pickups, Vans & Trucks
  reg("CAVCADE", "cavalcade", "suv_2_us_v8.awc", false, false, false, -0.5f);
  reg("CAVALCADE", "cavalcade", "suv_2_us_v8.awc", false, false, false, -0.5f);
  reg("FXT", "cavalcade2", "suv_2_us_v8.awc", false, false, false, -0.5f);
  reg("HUNTLEY", "baller", "suv_4_us_v8.awc", false, false, false, -0.5f);
  reg("HUNT", "baller", "suv_4_us_v8.awc", false, false, false, -0.5f);
  reg("LANDSTALKER", "landstalker", "suv_5_us_v8.awc", false, false, false, -0.5f);
  reg("LANSTALK", "landstalker", "suv_5_us_v8.awc", false, false, false, -0.5f);
  reg("PATRIOT", "patriot", "suv_2_us_v8.awc", false, false, false, -0.5f);
  reg("RANCHER", "rancherxl", "suv_4_us_v8.awc", false, false, false, -0.5f);
  reg("REBLA", "baller", "suv_5_us_v8.awc", false, false, false, -0.5f);
  reg("HABANERO", "habanero", "suv_3_us_v6.awc", false, false, false, -1.0f);
  reg("HABANRO", "habanero", "suv_3_us_v6.awc", false, false, false, -1.0f);
  reg("BOBCAT", "bobcatxl", "suv_4_us_v8.awc", false, false, false, -0.5f);
  reg("CONTENDER", "sandking", "suv_5_us_v8.awc", false, false, false, -0.5f);
  reg("BURRITO", "burrito", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("BURRITO2", "burrito2", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("MINIVAN", "minivan", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("MINVAN", "minivan", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("MOONBEAM", "minivan", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("MOONB", "minivan", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("PONY", "pony", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("SPEEDO", "speedo", "van_1_eur_4cyl.awc", false, false, false, -1.0f);
  reg("AMBULANCE", "ambulance", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("AMBULAN", "ambulance", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("BOXVLE", "boxville", "camper_van.awc", false, false, false, -1.0f);
  reg("BOXVILLE", "boxville", "camper_van.awc", false, false, false, -1.0f);
  reg("STOCKADE", "stockade", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("STOCK", "stockade", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("NSTOCK", "stockade", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("PSTOCK", "stockade", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("BENSON", "benson", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("MULE", "mule", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("YANKEE", "benson", "truck_medium_us_6cyl.awc", false, false, false, -1.0f);
  reg("PACKER", "packer", "truck_large_1_us_v12.awc", true, false, false, -1.0f);
  reg("PHANTOM", "phantom", "truck_large_1_us_v12.awc", true, false, false, -1.0f);
  reg("FLATBED", "flatbed", "truck_large_1_us_v12.awc", false, false, false, -1.0f);
  reg("FIRETRUK", "firetruk", "truck_large_1_us_v12.awc", false, false, false, -1.0f);
  reg("TRASH", "trash", "truck_large_1_us_v12.awc", false, false, false, -1.0f);
  reg("TRUSH", "trash", "truck_large_1_us_v12.awc", false, false, false, -1.0f);
  reg("BUS", "bus", "truck_large_1_us_v12.awc", false, false, true, -1.0f);

  // Motorcycles (type == 1)
  reg("NRG900", "double", "1000cc_racebike_2.awc", false, true, false, 0.0f);
  reg("BATI", "bati", "v_twin_2.awc", false, true, false, 0.0f);
  reg("BATI2", "bati2", "v_twin_2.awc", false, true, false, 0.0f);
  reg("DOUBLE", "double", "1000cc_racebike_2.awc", false, true, false, 0.0f);
  reg("HAKUCHOU", "double", "1000cc_racebike_2.awc", false, true, false, 0.0f);
  reg("PCJ", "pcj", "600cc_racebike.awc", false, true, false, 0.0f);
  reg("AKUMA", "akuma", "1000cc_racebike_2.awc", false, true, false, 0.0f);
  reg("VADER", "vader", "600cc_racebike.awc", false, true, false, 0.0f);
  reg("SANCHEZ", "sanchez", "sanchez.awc", false, true, false, 0.0f);
  reg("ZOMBIEB", "hexer", "chopper_1.awc", false, true, false, 0.0f);
  reg("ZOMB", "hexer", "chopper_1.awc", false, true, false, 0.0f);
  reg("HEXER", "hexer", "chopper_1.awc", false, true, false, 0.0f);
  reg("FREEWAY", "hexer", "chopper_2.awc", false, true, false, 0.0f);
  reg("HELLFURY", "hexer", "chopper_2.awc", false, true, false, 0.0f);
  reg("BOBBER", "daemon", "chopper_3.awc", false, true, false, 0.0f);
  reg("DAEMON", "daemon", "v_twin_1.awc", false, true, false, 0.0f);
  reg("ANGEL", "daemon", "v_twin_1.awc", false, true, false, 0.0f);
  reg("LYCAN", "bagger", "v_twin_2.awc", false, true, false, 0.0f);
  reg("NIGHTBLADE", "bagger", "v_twin_2.awc", false, true, false, 0.0f);
  reg("WOLFSBANE", "hexer", "chopper_3.awc", false, true, false, 0.0f);
  reg("FAGGIO", "faggio2", "sanchez.awc", false, false, false, -2.5f);

  // Class fallback defaults.
  VehicleAudioProfile def_car;
  def_car.dat151_name = "washington";
  def_car.awc_rel_path = "banks/granular/saloon_6_us_v8.awc";
  def_car.volume_db = -1.0f;
  default_car_id_ = AddOrUpdateProfile("__DEFAULT_CAR__", std::move(def_car));

  VehicleAudioProfile def_bike;
  def_bike.dat151_name = "pcj";
  def_bike.awc_rel_path = "banks/granular/600cc_racebike.awc";
  def_bike.has_overrun_pops = true;
  default_bike_id_ = AddOrUpdateProfile("__DEFAULT_BIKE__", std::move(def_bike));
}

void VehicleAudioMap::ApplyRelMetadata() {
  rel_bound_count_ = 0;
  if (rel_store_.CarCount() == 0 || rel_store_.GranularSoundCount() == 0) return;

  for (VehicleAudioProfile& p : profiles_) {
    if (p.dat151_name.empty()) continue;
    ResolvedCarAudio resolved;
    if (!rel_store_.ResolveCarAudio(p.dat151_name, resolved)) continue;

    if (resolved.has_granular_engine) {
      if (!p.awc_explicit_override && !resolved.player_awc_rel_path.empty()) {
        p.awc_rel_path = resolved.player_awc_rel_path;
      }
      if (!resolved.npc_awc_rel_path.empty()) {
        p.npc_awc_rel_path = resolved.npc_awc_rel_path;
      }
      p.tuning = resolved.tuning;
      p.npc_tuning = resolved.npc_tuning;
      p.has_rel_tuning = true;
      p.has_overrun_pops = p.has_overrun_pops || resolved.has_overrun_pops;
      p.volume_db = std::clamp(resolved.master_volume_db, -6.0f, 3.0f);
      p.engine_max_cone_db = resolved.engine_max_cone_db;
      p.exhaust_max_cone_db = resolved.exhaust_max_cone_db;
      p.engine_synth_def = resolved.engine_synth_def;
      p.engine_synth_preset = resolved.engine_synth_preset;
      p.exhaust_synth_def = resolved.exhaust_synth_def;
      p.exhaust_synth_preset = resolved.exhaust_synth_preset;
    }
    p.has_turbo = p.has_turbo || resolved.has_turbo;
    p.openness = resolved.openness;
    p.interior_openness = resolved.interior_openness;
    p.max_rolloff_player = resolved.max_rolloff_player;
    p.max_rolloff_npc = resolved.max_rolloff_npc;
    p.tier2_sfx = std::move(resolved.tier2_sfx);
    ++rel_bound_count_;
  }
}

void VehicleAudioMap::Load(const std::filesystem::path& mods_root) {
  mods_root_ = mods_root;
  LoadBuiltInDefaults();
  rel_store_ = RelMetadataStore{};
  if (!mods_root_.empty()) {
    rel_store_.LoadFromModsRoot(mods_root_);
  }
  const auto json_path = mods_root_ / "vehicle_map.json";
  std::error_code ec;
  if (std::filesystem::exists(json_path, ec)) {
    LoadJsonOverrides(json_path);
  }
  ApplyRelMetadata();
}

void VehicleAudioMap::LoadJsonOverrides(const std::filesystem::path& json_path) {
  std::ifstream f(json_path);
  if (!f) return;
  std::ostringstream ss;
  ss << f.rdbuf();
  const std::string text = ss.str();

  JsonCursor cur{text, 0};
  if (!cur.Match('{')) return;

  while (cur.p < text.size()) {
    cur.SkipWs();
    if (cur.Match('}')) break;
    std::string top_key;
    if (!cur.ParseString(top_key) || !cur.Match(':')) break;

    if (top_key == "vehicles" && cur.Match('{')) {
      while (cur.p < text.size()) {
        cur.SkipWs();
        if (cur.Match('}')) break;
        std::string model_key;
        if (!cur.ParseString(model_key) || !cur.Match(':') || !cur.Match('{')) break;

        const std::string model_upper = ToUpper(model_key);
        VehicleAudioProfile prof;
        if (auto it = model_to_id_.find(model_upper); it != model_to_id_.end()) {
          prof = profiles_[size_t(it->second)];
        }

        while (cur.p < text.size()) {
          cur.SkipWs();
          if (cur.Match('}')) break;
          std::string field;
          if (!cur.ParseString(field) || !cur.Match(':')) break;
          if (field == "dat151") {
            cur.ParseString(prof.dat151_name);
          } else if (field == "awc") {
            if (cur.ParseString(prof.awc_rel_path)) prof.awc_explicit_override = true;
          } else if (field == "turbo") {
            cur.ParseBool(prof.has_turbo);
          } else if (field == "overrun_pops") {
            cur.ParseBool(prof.has_overrun_pops);
          } else if (field == "rear_engine") {
            cur.ParseBool(prof.rear_engine);
          } else if (field == "volume_db") {
            cur.ParseFloat(prof.volume_db);
          } else if (field == "idle_revs") {
            cur.ParseFloat(prof.idle_revs);
          } else if (field == "redline_revs") {
            cur.ParseFloat(prof.redline_revs);
          } else {
            cur.SkipValue();
          }
          cur.Match(',');
        }
        if (!prof.awc_rel_path.empty() || !prof.dat151_name.empty()) {
          AddOrUpdateProfile(model_upper, std::move(prof));
        }
        cur.Match(',');
      }
    } else {
      cur.SkipValue();
    }
    cur.Match(',');
  }
}

int16_t VehicleAudioMap::Resolve(std::string_view model_name_upper, uint32_t vehicle_type) const {
  if (vehicle_type != 0u && vehicle_type != 1u) return -1;
  if (!model_name_upper.empty()) {
    auto it = model_to_id_.find(ToUpper(model_name_upper));
    if (it != model_to_id_.end()) return it->second;
  }
  return (vehicle_type == 1u) ? default_bike_id_ : default_car_id_;
}

const VehicleAudioProfile* VehicleAudioMap::GetProfile(int16_t bank_id) const {
  if (bank_id < 0 || size_t(bank_id) >= profiles_.size()) return nullptr;
  return &profiles_[size_t(bank_id)];
}

}  // namespace gtav_audio
