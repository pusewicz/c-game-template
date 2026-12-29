// flags: -O0 -fsanitize=address
// expect: stack-use-after-return
static int *dangling(void) {
  int local = 1;
  int *pointer = &local;
  return pointer;
}
int main(void) {
  return *dangling();
}
