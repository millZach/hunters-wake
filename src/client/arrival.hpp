#pragma once
#include <SDL3/SDL.h>

namespace undertow {
class Controller;
struct NetworkOptions;
bool chooseHunt(SDL_Window*,Controller&,NetworkOptions&,bool& island,bool& duel);
void showArrival(SDL_Window* window,bool pad,const char* senses,bool island=false);
}
