// SPDX-License-Identifier: MIT
#include <ps4-kit/mouse_events.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    Ps4KitMouseRecord records[4];
    memset(records, 0, sizeof(records));
    records[0].connected=1; records[0].dx=5; records[0].buttons=1;
    records[1].connected=1; records[1].wheel=-1; records[1].buttons=4;
    records[2].connected=0; records[2].dx=99; records[2].buttons=UINT32_MAX;
    records[3].connected=1; records[3].dy=-2; records[3].tilt=1; records[3].buttons=2;
    Ps4KitMouseBatch batch;
    assert(!ps4_kit_mouse_batch(4, records, 4, &batch));
    assert(batch.records==4 && batch.connected==3 && batch.disconnected==1);
    assert(batch.movement==2 && batch.wheel==1 && batch.tilt==1 && batch.buttons_seen==7);
    Ps4KitMouseBatch before=batch;
    assert(ps4_kit_mouse_batch(-17, records, 4, &batch)==EIO);
    assert(!memcmp(&batch,&before,sizeof(batch)));
    assert(ps4_kit_mouse_batch(5, records, 4, &batch)==EINVAL);
    assert(!memcmp(&batch,&before,sizeof(batch)));
    records[3].connected=2;
    assert(ps4_kit_mouse_batch(4, records, 4, &batch)==EINVAL);
    assert(!memcmp(&batch,&before,sizeof(batch)));
    assert(ps4_kit_mouse_batch(1, NULL, 4, &batch)==EINVAL);
    assert(ps4_kit_mouse_batch(0, NULL, 0, &batch)==EINVAL);
    assert(ps4_kit_mouse_batch(0, NULL, 65, &batch)==EINVAL);
    assert(ps4_kit_mouse_batch(0, NULL, 4, NULL)==EINVAL);
    assert(!ps4_kit_mouse_batch(0, NULL, 4, &batch));
    assert(!batch.records && !batch.connected && !batch.disconnected && !batch.buttons_seen);
    Ps4KitMouseSnapshot snapshot;
    Ps4KitMouseChanges changes;
    memset(&snapshot, 0, sizeof(snapshot)); memset(&changes, 0, sizeof(changes));
    Ps4KitMouseRecord event;
    memset(&event, 0, sizeof(event));
    event.connected=1; event.buttons=1; event.dx=5; event.dy=-8;
    event.wheel=-1; event.tilt=2;
    assert(!ps4_kit_mouse_update(&snapshot,&event,1,&changes));
    assert(changes.connected && !changes.disconnected && changes.pressed==1 && !changes.released);
    assert(changes.dx==5 && changes.dy==-8 && changes.wheel==-1 && changes.tilt==2);
    assert(!ps4_kit_mouse_update(&snapshot,&event,2,&changes));
    assert(!changes.connected && !changes.disconnected && !changes.pressed && !changes.released);
    assert(changes.dx==5 && changes.dy==-8);
    event.buttons=6; event.dx=INT32_MIN; event.dy=INT32_MAX;
    assert(!ps4_kit_mouse_update(&snapshot,&event,3,&changes));
    assert(changes.pressed==6 && changes.released==1);
    assert(changes.dx==INT32_MIN && changes.dy==INT32_MAX);
    unsigned char state_before[sizeof(snapshot)], changes_before[sizeof(changes)];
    memcpy(state_before,&snapshot,sizeof(snapshot)); memcpy(changes_before,&changes,sizeof(changes));
    assert(ps4_kit_mouse_update(&snapshot,&event,3,&changes)==EINVAL);
    assert(ps4_kit_mouse_update(&snapshot,&event,2,&changes)==EINVAL);
    event.connected=2;
    assert(ps4_kit_mouse_update(&snapshot,&event,4,&changes)==EINVAL);
    assert(ps4_kit_mouse_update(&snapshot,NULL,4,&changes)==EINVAL);
    assert(ps4_kit_mouse_update(NULL,&event,4,&changes)==EINVAL);
    assert(ps4_kit_mouse_update(&snapshot,&event,4,NULL)==EINVAL);
    assert(!memcmp(state_before,&snapshot,sizeof(snapshot)) &&
           !memcmp(changes_before,&changes,sizeof(changes)));
    event.connected=0; event.buttons=UINT32_MAX;
    assert(!ps4_kit_mouse_update(&snapshot,&event,4,&changes));
    assert(changes.disconnected && changes.released==6 && !changes.pressed);
    assert(!changes.dx && !changes.dy && !changes.wheel && !changes.tilt && !snapshot.buttons);
    assert(!ps4_kit_mouse_update(&snapshot,&event,5,&changes));
    assert(!changes.disconnected && !changes.released);
    event.connected=1; event.buttons=2;
    assert(!ps4_kit_mouse_update(&snapshot,&event,6,&changes));
    assert(changes.connected && changes.pressed==2 && !changes.released);
    puts("PASS mouse record ABI, transitions, deltas, sequence and disconnect");
    return 0;
}
