#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <array>
#include <cstdint>
#include <optional>
#include <unordered_set>
#include <vector>

#include "game_controller.hpp"

class GameModel : public QObject {
  Q_OBJECT

  Q_PROPERTY(QVariantList tiles READ tiles NOTIFY stateChanged)
  Q_PROPERTY(int pawnPos READ pawnPos NOTIFY pawnPosChanged)
  Q_PROPERTY(int waterPos READ waterPos NOTIFY waterPosChanged)
  Q_PROPERTY(bool isGoal READ isGoal NOTIFY isGoalChanged)
  Q_PROPERTY(QString message READ message WRITE setMessage NOTIFY messageChanged)
  Q_PROPERTY(int currentLevel READ currentLevel NOTIFY currentLevelChanged)
  Q_PROPERTY(int totalLevels READ totalLevels NOTIFY currentLevelChanged)

 public:
  explicit GameModel(QObject* parent = nullptr)
      : QObject(parent), message_(QStringLiteral("Welcome to Temple Trap!")) {
    loadLevelsFromJson();
    if (!levels_.empty()) {
      loadLevel(1);
    }
  }

  QVariantList tiles() const { return tiles_; }
  int pawnPos() const { return pawn_pos_; }
  int waterPos() const { return water_pos_; }
  bool isGoal() const { return is_goal_; }
  QString message() const { return message_; }
  int currentLevel() const { return current_level_; }
  int totalLevels() const { return static_cast<int>(levels_.size()); }

  void setMessage(const QString& value) {
    if (message_ != value) {
      message_ = value;
      emit messageChanged();
    }
  }

  Q_INVOKABLE bool load_custom_level(const QVariantList& tile_configs,
                                     int pawn_pos) {
    input_tile_data_t input_data{};
    input_data[0] = {0, 0};  // Goal is always 0

    std::unordered_set<int> used_pos;
    for (const QVariant& item : tile_configs) {
      const QVariantMap cfg = item.toMap();
      const int tid = cfg.value(QStringLiteral("id")).toInt();
      const int pos = cfg.value(QStringLiteral("pos")).toInt();
      const int orient = cfg.value(QStringLiteral("orientation"), 1).toInt();
      if (tid < 1 || tid > 8 || pos < 1 || pos > 9) {
        return false;
      }
      input_data[static_cast<std::size_t>(tid)] = {
          static_cast<std::int8_t>(pos), static_cast<std::int8_t>(orient)};
      used_pos.insert(pos);
    }

    // Infer water position
    bool found_water = false;
    for (int pos = 1; pos <= 9; ++pos) {
      if (used_pos.find(pos) == used_pos.end()) {
        input_data[static_cast<std::size_t>(TileNames::Water)] = {
            static_cast<std::int8_t>(pos), 0};
        found_water = true;
        break;
      }
    }
    if (!found_water) return false;

    GameController new_controller(input_data,
                                  static_cast<std::int8_t>(pawn_pos));
    bool is_solvable = new_controller.is_goal();
    if (!is_solvable) {
      if (new_controller.get_hint().has_value()) {
        is_solvable = true;
      }
    }
    if (!is_solvable) return false;

    controller_.emplace(std::move(new_controller));
    updateOrientations(input_data);
    current_level_ = 0;  // 0 indicates Custom Level in GameScreen.qml
    setMessage(QStringLiteral("Custom Level Start!"));
    syncState();
    emit currentLevelChanged();
    return true;
  }

  Q_INVOKABLE void next_level() {
    if (current_level_ < static_cast<int>(levels_.size())) {
      loadLevel(current_level_ + 1);
    } else {
      setMessage(QStringLiteral("You finished all levels!"));
    }
  }

  Q_INVOKABLE void moveTile(int from_pos) {
    if (!controller_.has_value()) return;
    if (controller_->move_tile(static_cast<std::int8_t>(from_pos))) {
      setMessage(QStringLiteral("Tile moved."));
      syncState();
    } else {
      setMessage(QStringLiteral("Invalid tile move!"));
    }
  }

  Q_INVOKABLE void movePawn(int to_pos) {
    if (!controller_.has_value()) return;
    if (controller_->move_pawn(static_cast<std::int8_t>(to_pos))) {
      setMessage(QStringLiteral("Pawn moved."));
      syncState();
    } else {
      setMessage(QStringLiteral("Invalid pawn move!"));
    }
  }

  Q_INVOKABLE void hint() {
    if (!controller_.has_value()) return;
    auto hint_state = controller_->get_hint();
    if (hint_state.has_value()) {
      controller_->set_state(*hint_state);
      setMessage(QStringLiteral("Hint applied."));
      syncState();
    } else if (controller_->is_goal()) {
      setMessage(QStringLiteral("Already at goal!"));
    } else {
      setMessage(QStringLiteral("No path found!"));
    }
  }

 signals:
  void stateChanged();
  void pawnPosChanged();
  void waterPosChanged();
  void isGoalChanged();
  void messageChanged();
  void currentLevelChanged();

 private:
  struct LevelConfig {
    input_tile_data_t tiles{};
    std::int8_t pawn = 1;
  };

  std::vector<LevelConfig> levels_;
  std::optional<GameController> controller_;
  std::array<int, static_cast<std::size_t>(TileNames::End)> orientations_{};

  QVariantList tiles_;
  int pawn_pos_ = 0;
  int water_pos_ = 0;
  bool is_goal_ = false;
  QString message_;
  int current_level_ = 0;

  void loadLevelsFromJson() {
    QString levels_path =
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("levels.json"));
#ifdef TEMPLE_TRAP_SOURCE_DIR
    if (!QFile::exists(levels_path)) {
      levels_path = QDir(QStringLiteral(TEMPLE_TRAP_SOURCE_DIR))
                        .filePath(QStringLiteral("levels.json"));
    }
#endif

    QFile file(levels_path);
    if (!file.open(QIODevice::ReadOnly)) {
      setMessage(QStringLiteral("Failed to load levels.json"));
      return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    const QJsonArray arr = doc.object().value(QStringLiteral("levels")).toArray();

    levels_.clear();
    for (const QJsonValue& val : arr) {
      const QJsonObject obj = val.toObject();
      LevelConfig cfg;
      cfg.pawn = static_cast<std::int8_t>(obj.value(QStringLiteral("pawn")).toInt());
      const QJsonArray tiles_arr = obj.value(QStringLiteral("tiles")).toArray();
      for (int i = 0; i < tiles_arr.size() &&
                      i < static_cast<int>(TileNames::End);
           ++i) {
        const QJsonArray pair = tiles_arr[i].toArray();
        cfg.tiles[static_cast<std::size_t>(i)] = {
            static_cast<std::int8_t>(pair[0].toInt()),
            static_cast<std::int8_t>(pair[1].toInt())};
      }
      levels_.push_back(cfg);
    }
  }

  void updateOrientations(const input_tile_data_t& data) {
    for (std::size_t i = 0; i < static_cast<std::size_t>(TileNames::End); ++i) {
      orientations_[i] = data[i].second;
    }
  }

  void loadLevel(int level) {
    if (level < 1 || level > static_cast<int>(levels_.size())) return;
    current_level_ = level;
    const auto& cfg = levels_[static_cast<std::size_t>(level - 1)];
    controller_.emplace(cfg.tiles, cfg.pawn);
    updateOrientations(cfg.tiles);
    setMessage(QStringLiteral("Level %1 Start!").arg(level));
    syncState();
    emit currentLevelChanged();
  }

  void syncState() {
    if (!controller_.has_value()) return;
    const State state = controller_->get_current_state();

    pawn_pos_ = state.pawn_pos;
    water_pos_ = state.water_pos;
    is_goal_ = controller_->is_goal();

    QVariantList list;
    list.reserve(8);
    for (int pos = 1; pos <= 9; ++pos) {
      const TileNames t_name = state.tiles[static_cast<std::size_t>(pos)];
      if (t_name != TileNames::Water) {
        const auto tid = static_cast<std::size_t>(t_name);
        QVariantMap entry;
        entry.insert(QStringLiteral("id"), static_cast<int>(tid));
        entry.insert(QStringLiteral("pos"), pos);
        entry.insert(QStringLiteral("orientation"), orientations_[tid]);
        list.append(entry);
      }
    }

    tiles_ = std::move(list);
    emit stateChanged();
    emit pawnPosChanged();
    emit waterPosChanged();
    emit isGoalChanged();
  }
};
