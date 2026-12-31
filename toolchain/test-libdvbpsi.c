// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>
#include <stdio.h>
#include <string.h>
#include <dvbpsi/dvbpsi.h>
#include <dvbpsi/descriptor.h>
#include <dvbpsi/psi.h>
#include <dvbpsi/pat.h>
#include <dvbpsi/pmt.h>

static void pat_received(void *opaque, dvbpsi_pat_t *pat)
{
    unsigned *count = opaque;
    assert(pat->i_ts_id == 7 && pat->i_version == 2 && pat->b_current_next);
    assert(pat->p_first_program && pat->p_first_program->i_number == 42 &&
           pat->p_first_program->i_pid == 0x1000 && !pat->p_first_program->p_next);
    ++*count;
    dvbpsi_pat_delete(pat);
}

static void pmt_received(void *opaque, dvbpsi_pmt_t *pmt)
{
    unsigned *count = opaque;
    assert(pmt->i_program_number == 42 && pmt->i_pcr_pid == 0x100);
    assert(pmt->p_first_es && pmt->p_first_es->i_type == 0x1b && pmt->p_first_es->i_pid == 0x100);
    const dvbpsi_pmt_es_t *audio = pmt->p_first_es->p_next;
    assert(audio && audio->i_type == 0x0f && audio->i_pid == 0x101 && !audio->p_next);
    ++*count;
    dvbpsi_pmt_delete(pmt);
}

static void push(dvbpsi_t *decoder, const dvbpsi_psi_section_t *section, unsigned pid,
                 unsigned counter, bool corrupt)
{
    uint8_t packet[188];
    memset(packet, 0xff, sizeof packet);
    packet[0] = 0x47;
    packet[1] = 0x40 | (pid >> 8);
    packet[2] = pid & 0xff;
    packet[3] = 0x10 | (counter & 0xf);
    packet[4] = 0;
    assert(section && !section->p_next && (size_t)section->i_length + 3 <= sizeof(packet) - 5);
    size_t n = section->i_length + 3;
    memcpy(packet + 5, section->p_data, n);
    if (corrupt) packet[5 + n - 1] ^= 1;
    (void)dvbpsi_packet_push(decoder, packet);
}

int main(void)
{
    unsigned count = 0;
    dvbpsi_t *decoder = dvbpsi_new(NULL, DVBPSI_MSG_NONE);
    assert(decoder && dvbpsi_pat_attach(decoder, pat_received, &count));
    dvbpsi_pat_t *pat = dvbpsi_pat_new(7, 2, true);
    assert(pat && dvbpsi_pat_program_add(pat, 42, 0x1000));
    dvbpsi_psi_section_t *section = dvbpsi_pat_sections_generate(decoder, pat, 10);
    assert(section && dvbpsi_ValidPSISection(section));
    push(decoder, section, 0, 0, true);
    assert(count == 0);
    push(decoder, section, 0, 1, false);
    assert(count == 1);
    dvbpsi_DeletePSISections(section);
    dvbpsi_pat_delete(pat);
    dvbpsi_pat_detach(decoder);
    dvbpsi_delete(decoder);

    count = 0;
    decoder = dvbpsi_new(NULL, DVBPSI_MSG_NONE);
    assert(decoder && dvbpsi_pmt_attach(decoder, 42, pmt_received, &count));
    dvbpsi_pmt_t *pmt = dvbpsi_pmt_new(42, 1, true, 0x100);
    assert(pmt && dvbpsi_pmt_es_add(pmt, 0x1b, 0x100) && dvbpsi_pmt_es_add(pmt, 0x0f, 0x101));
    section = dvbpsi_pmt_sections_generate(decoder, pmt);
    assert(section && dvbpsi_ValidPSISection(section));
    push(decoder, section, 0x1000, 0, true);
    assert(count == 0);
    push(decoder, section, 0x1000, 1, false);
    assert(count == 1);
    dvbpsi_DeletePSISections(section);
    dvbpsi_pmt_delete(pmt);
    dvbpsi_pmt_detach(decoder);
    dvbpsi_delete(decoder);
    puts("PAT/PMT : CRC invalides refusés, programmes et pistes AVC/AAC vérifiés");
    return 0;
}
