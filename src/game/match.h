#pragma once

namespace game {

// the ports of the players of a split-screen game, bit n for port n; 0 outside one. It lasts from the choice of the
// second player's character to the way back to the multiplayer menu, the scores and a match played again included: a
// controller that sleeps between two matches must not renumber the players. Any thread, once the image is in memory
unsigned MatchPorts();
// a match is being played, not its menus or its scores
bool MatchPlayed();

}  // namespace game
