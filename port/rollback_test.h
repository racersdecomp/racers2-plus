// Rollback experiment (NETWORKING.md "Rollback"). Only in the build configured with -DLR2_ROLLBACK=ON (tools/rollback.py); every call
// site is inside #ifdef LR2_ROLLBACK_TEST, so the normal build has none of it.
#ifndef LR2_ROLLBACK_TEST_H
#define LR2_ROLLBACK_TEST_H

class cObjectList;
class cGameLoopTimeController;

// Around each simulation tick of AppMainLoop. Does nothing unless the environment variable LR2_ROLLBACK is set.
void RollbackBeforeTick(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_dt);
void RollbackAfterTick();

#endif
