#include "CoopTrial.h"

#include <sstream>
#include <utility>

#include "RunInternal.h"
#include "content/ContentInternal.h"
#include "world/Run.h"

namespace {
std::vector<std::string> Split(const std::string& value, char delimiter) {
  std::istringstream input(value);
  std::vector<std::string> fields;
  std::string field;
  while (std::getline(input, field, delimiter)) fields.push_back(field);
  return fields;
}

bool ReadNumber(const std::string& text, int& value) {
  std::istringstream input(text);
  return (input >> value) && input.eof() && value >= 0;
}

bool ReadSeat(const std::string& section, CoopFrame::Seat& seat) {
  const auto fields = Split(section, '|');
  if (fields.size() != 13 || fields[0] != "P" || fields[1].empty() ||
      !ReadNumber(fields[2], seat.hp) || !ReadNumber(fields[3], seat.max_hp) ||
      seat.hp > seat.max_hp || seat.max_hp == 0 || !ReadNumber(fields[4], seat.block) ||
      !ReadNumber(fields[5], seat.energy) || !ReadNumber(fields[11], seat.draw) ||
      !ReadNumber(fields[12], seat.discard)) return false;
  if ((fields[7] != "0" && fields[7] != "1") || fields[8] != (seat.hp ? "0" : "1")) return false;
  seat.name = fields[1];
  seat.status = fields[6];
  seat.ended = fields[7] == "1";
  for (const auto& text : Split(fields[10], ',')) {
    int id = 0;
    if (!ReadNumber(text, id) || core::GetCard(id).id < 0) return false;
    seat.hand.push_back(id);
  }
  return true;
}
}  // 匿名命名空间

bool CoopFrame::Read(const std::string& snapshot) {
  const auto parts = Split(snapshot, '@');
  CoopFrame next;
  if (parts.size() != 5 || !ReadSeat(parts[0], next.seats[0]) ||
      !ReadSeat(parts[1], next.seats[1])) return false;
  const auto enemy_fields = Split(parts[2], '|');
  if (enemy_fields.size() != 7 || enemy_fields[0] != "E" ||
      !ReadNumber(enemy_fields[2], next.hp) || !ReadNumber(enemy_fields[3], next.max_hp) ||
      next.max_hp == 0 || next.hp > next.max_hp || parts[3].find("L|") != 0) return false;
  next.enemy = enemy_fields[1];
  next.status = enemy_fields[5];
  next.intent = enemy_fields[6];
  const auto log = Split(parts[3].substr(2), '~');
  if (!log.empty()) next.message = log.back();
  if (parts[4] != "R|0|0" && parts[4] != "R|1|0" && parts[4] != "R|1|1") return false;
  next.over = parts[4] != "R|0|0";
  next.won = parts[4] == "R|1|1";
  *this = std::move(next);
  return true;
}

bool CoopTrial::Start(const core::Run& run) {
  // B 暂未实现 MakeSetups()。只在此处读取大厅选好的角色编号，不保存席位引用。
  const auto& seats = run.players();
  if (seats.size() != 2) return false;
  for (int i = 0; i < 2; ++i) {
    const auto role = core::TrialCharacter(seats[i].id);
    names_[i] = role.name;
    players_[i].BeginEncounter({role.id, role.name, role.max_hp, role.max_hp, role.deck, role.relics},
                               true, run.seed() + i);
  }
  ended_.fill(false);
  message_ = "双方可以同时出牌。都结束回合后，洪钟会攻击每名存活的玩家。";
  return true;
}

bool CoopTrial::CanAct(int seat) const {
  return seat >= 0 && seat < 2 && !ended_[seat] && !players_[seat].Finished();
}

void CoopTrial::ShareBell(int from) {
  const auto& bell = players_[from];
  auto& other = players_[1 - from];
  other.target_hp = bell.target_hp;
  other.poison = bell.poison;
  other.vulnerable = bell.vulnerable;
}

bool CoopTrial::Play(int seat, int slot) {
  if (!CanAct(seat)) return false;
  auto& player = players_[seat];
  if (slot < 0 || slot >= static_cast<int>(player.hand.size())) return false;
  if (!player.Play(player.hand[slot], slot)) return false;
  ShareBell(seat);
  // 同一条日志会发给两端，按身份标记出牌人，避免加入者把自己的操作看成队友出牌。
  message_ = (seat == 0 ? "房主 · " : "加入者 · ") + player.message;
  return true;
}

bool CoopTrial::End(int seat) {
  if (!CanAct(seat)) return false;
  ended_[seat] = true;
  if (CanAct(1 - seat)) {
    message_ = seat == 0 ? "房主已结束回合，加入者还可以出牌。" : "加入者已结束回合，房主还可以出牌。";
    return true;
  }
  // 两人从同一份钟状态分别结算护盾和失血。取本次行动者的钟状态，毒伤不会叠算两次。
  for (auto& player : players_) {
    if (player.player_hp > 0) player.EndTurn();
  }
  ShareBell(seat);
  ended_.fill(false);
  message_ = players_[seat].target_hp == 0 ? "余毒击破了洪钟。" : "回合已结算，请查看新的手牌与意图。";
  return true;
}

std::string CoopTrial::Snapshot() const {
  // 字段按接口契约 4.4 排列。联机演练没有开局遗物，因此保留空的遗物列表字段。
  std::ostringstream out;
  for (int i = 0; i < 2; ++i) {
    const auto& player = players_[i];
    out << "P|" << names_[i] << '|' << player.player_hp << '|' << player.player_max << '|'
        << player.block << '|' << player.energy << "|第 " << player.turn << " 回合|"
        << ended_[i] << '|' << (player.player_hp == 0) << "||";
    for (size_t j = 0; j < player.hand.size(); ++j) {
      if (j) out << ',';
      out << player.hand[j];
    }
    out << '|' << player.draw_pile.size() << '|' << player.discard.size() << '@';
  }
  const auto& bell = players_[players_[0].player_hp > 0 ? 0 : 1];
  const bool won = bell.target_hp == 0;
  const bool over = won || (players_[0].player_hp == 0 && players_[1].player_hp == 0);
  out << "E|" << TrialBell(true).name << '|' << bell.target_hp << '|' << bell.target_max
      << "|0|中毒 " << bell.poison << " 层|";
  if (bell.Incoming()) out << "全体攻击 " << bell.Incoming();
  else out << "蓄势，下回合攻击 " << bell.NextIncoming();
  out << "@L|" << message_ << "~@R|" << over << '|' << won;
  return out.str();
}
