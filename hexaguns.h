#ifndef _HEXAGUNS_H_
#define _HEXAGUNS_H_

typedef struct {
    float x;
    float y;
    float vx;
    float vy;
    float speed;
} Ship;

typedef struct {
    float time;
    int width;
    int height;
    Ship* ships;
    size_t num_ships;
} State;

#endif /* _HEXAGUNS_H_ */
