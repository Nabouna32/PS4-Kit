// SPDX-License-Identifier: MIT
#include <ps4-kit/mouse.h>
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
    puts("PASS mouse record ABI, empty/error distinction and disconnected fields");
    return 0;
}
