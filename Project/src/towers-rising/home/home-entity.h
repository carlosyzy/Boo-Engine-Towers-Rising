#ifndef HOME_ENTITY_H
#define HOME_ENTITY_H

class HomeUI;

/**
 * @brief Home场景实体，持有场景内组件实例，供其他地方调用
 */
class HomeEntity {
public:
    static HomeUI* homeUI;   // HomeUI实例(HomeUI::OnAwake中赋值)
};

#endif // HOME_ENTITY_H
