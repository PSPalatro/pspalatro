/* Simple unit test scaffold example
 * Demonstrates building and running host-side unit tests.
 */
#include <stdio.h>
#include <assert.h>

int add(int a, int b) { return a + b; }

int main(void)
{
    /* Basic assertion test */
    assert(add(2, 3) == 5);
    printf("OK: add(2,3)==5\n");
    return 0;
}
