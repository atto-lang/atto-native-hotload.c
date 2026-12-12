#ifndef ATTO_FIXTURE_DELTA
#error ATTO_FIXTURE_DELTA required
#endif
int atto_fixture_step(int value)
{
    return value + ATTO_FIXTURE_DELTA;
}
