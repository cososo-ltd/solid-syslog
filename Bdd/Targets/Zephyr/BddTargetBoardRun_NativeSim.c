/* A run as a program of the machine it was built on - see BddTargetBoard.h.
 *
 * The run ends through the simulator's own exit, which becomes the program's
 * exit status. */
#include "BddTargetBoard.h"

#include <posix_board_if.h>

void BddTargetBoard_Exit(int status)
{
    posix_exit(status);
}
