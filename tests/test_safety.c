#include <setjmp.h>
#include <stdint.h>

#include "base/bytes.h"
#include "base/defer.h"
#include "base/pool.h"
#include "base/variant.h"

DEFINE_SLICE(Numbers, int);
DEFINE_POOL(Enemy, enemy, 2);

typedef enum Shape_Kind {
  SHAPE_CIRCLE,
  SHAPE_SQUARE,
} Shape_Kind;

typedef struct {
  Shape_Kind kind;
  union {
    f32 radius;
    int side;
  } as;
} Shape;

static jmp_buf after_stop;

static void leave(char const *file, int line, char const *message) {
  (void)file;
  (void)line;
  (void)message;
  longjmp(after_stop, 1);
}

#define EXPECT_STOP(expression)                                                                    \
  do {                                                                                             \
    guard_set_handler(leave);                                                                      \
    bool volatile stopped = true;                                                                  \
    if (setjmp(after_stop) == 0) {                                                                 \
      (void)(expression);                                                                          \
      stopped = false;                                                                             \
    }                                                                                              \
    guard_set_handler(nullptr);                                                                    \
    GUARD(stopped);                                                                                \
  } while (0)

static void test_a_slice_reads_and_writes_only_its_items(void) {
  static int items[] = {1, 2, 3, 4};
  Numbers const all = slice_of(Numbers, items);
  slice_at(all, 3) = 5;
  GUARD(all.count == 4 && items[3] == 5);
  EXPECT_STOP(slice_at(all, 4));
  EXPECT_STOP(slice_at(all, SIZE_MAX));
}

static void test_a_range_stays_in_its_slice(void) {
  static int items[] = {1, 2, 3, 4};
  Numbers const all = slice_of(Numbers, items);
  Numbers const middle = slice_range(all, 1, 3);
  GUARD(middle.count == 2 && slice_at(middle, 0) == 2 && slice_at(middle, 1) == 3);
  EXPECT_STOP(slice_at(middle, 2));
  GUARD(slice_from(all, 4).count == 0);
  EXPECT_STOP(slice_from(all, 5));
  EXPECT_STOP(slice_range(all, 3, 2));
  Numbers const empty = {};
  GUARD(slice_from(empty, 0).count == 0);
  EXPECT_STOP(slice_at(empty, 0));
}

static void test_chars_keep_the_length_of_a_text(void) {
  GUARD(chars_from("").count == 0);
  Chars const text = chars_from("key");
  GUARD(text.count == 3 && slice_at(text, 2) == 'y');
}

static void test_a_variant_gives_only_its_kind(void) {
  Shape shape = {.kind = SHAPE_SQUARE, .as.side = 3};
  *variant_get(&shape, SHAPE_SQUARE, side) += 1;
  GUARD(*variant_get(&shape, SHAPE_SQUARE, side) == 4);
  EXPECT_STOP(variant_get(&shape, SHAPE_CIRCLE, radius));
}

static void test_a_released_id_is_never_live_again(void) {
  Enemy_Pool pool = {};
  GUARD(!enemy_is_live(&pool, (Enemy_Id){}));
  Enemy_Id const first = enemy_acquire(&pool);
  Enemy_Id const second = enemy_acquire(&pool);
  GUARD(enemy_index(&pool, first) == 0 && enemy_index(&pool, second) == 1);
  GUARD(!enemy_is_live(&pool, enemy_acquire(&pool)));
  enemy_release(&pool, first);
  GUARD(!enemy_is_live(&pool, first) && enemy_is_live(&pool, second));
  EXPECT_STOP(enemy_index(&pool, first));
  EXPECT_STOP((enemy_release(&pool, first), 0));
  Enemy_Id const third = enemy_acquire(&pool);
  GUARD(third.index == first.index && third.generation != first.generation);
  GUARD(enemy_is_live(&pool, third) && !enemy_is_live(&pool, first));
  GUARD(!enemy_is_live(&pool, (Enemy_Id){.index = 2, .generation = 1}));
}

static int cleanup_order;

static void record_cleanup(int const *value) {
  cleanup_order = cleanup_order * 10 + *value;
}

static bool leave_early(bool early) {
  DEFER(record_cleanup) int const first = 1;
  if (early) {
    return first == 1;
  }
  DEFER(record_cleanup) int const second = 2;
  return second == 1;
}

static void test_cleanup_runs_at_each_exit_in_reverse_order(void) {
  GUARD(leave_early(true) && cleanup_order == 1);
  cleanup_order = 0;
  GUARD(!leave_early(false) && cleanup_order == 21);
}

int main(void) {
  test_a_slice_reads_and_writes_only_its_items();
  test_a_range_stays_in_its_slice();
  test_chars_keep_the_length_of_a_text();
  test_a_variant_gives_only_its_kind();
  test_a_released_id_is_never_live_again();
  test_cleanup_runs_at_each_exit_in_reverse_order();
  return 0;
}
