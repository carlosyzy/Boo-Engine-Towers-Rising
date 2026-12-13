#ifndef GAME_BASE_TYPE_H
#define GAME_BASE_TYPE_H

/**
 * @brief 实体类型
 * 玩家/怪物/可被攻击的建筑物等实体的公共类型枚举
 * 后续可在此扩展更多实体相关的枚举/类型定义
 */
enum class EObjectType {
    None = -1,
    Player = 0,
    Monster = 1,
    Build = 2,
};

#endif // GAME_BASE_TYPE_H
