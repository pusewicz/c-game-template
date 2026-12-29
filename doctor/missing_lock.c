// flags: -Wthread-safety -Werror
// expect: requires holding
#include "base/guard.h"
typedef struct CAPABILITY("mutex") {
  int raw;
} Lock;
typedef struct {
  Lock lock;
  int jobs GUARDED_BY(lock);
} Queue;
int main(void) {
  Queue queue = {0};
  queue.jobs++;
  return 0;
}
