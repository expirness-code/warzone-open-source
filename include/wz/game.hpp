#pragma once

#include "wz/scene.hpp"

namespace wz {

class Game {
public:
    Game();

    void move_player(float forward, float right);
    void rotate_player(float delta_yaw);
    void update(float delta_time);

    Scene& scene();
    const Scene& scene() const;
    Camera& camera();
    const Camera& camera() const;

    int score() const;
    int remaining() const;
    bool finished() const;

private:
    Scene scene_;
    Camera camera_;
    float yaw_ = 0.0F;
    int score_ = 0;
    int remaining_ = 0;
};

}
