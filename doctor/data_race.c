// flags: -O1 -fsanitize=thread
// expect: data race
#include <pthread.h>
static int counter;
static void *work(void *arg) {
  for (int i = 0; i < 1000; i++) {
    counter++;
  }
  return arg;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, nullptr, work, nullptr);
  pthread_create(&b, nullptr, work, nullptr);
  pthread_join(a, nullptr);
  pthread_join(b, nullptr);
  return 0;
}
