/* STUDENT FILE: Part 3 - Direct-mapped L1 plus victim cache.
 * Implement only this mode here; cache.c supplies initialization/dispatch.
 * Keep helpers static and in this file. Do not call another student module.
 * Record CPU and lookup events through stats_record(). Memory transfers
 * record their own events automatically; never record those twice.
 */
#include <string.h>
#include "cache_impl.h"
#include "memory.h"
#include "stats.h"

static L1Line *victim_load_line(Cache *cache, uint32_t block)
{
    uint32_t index = block % L1_LINES;
    uint32_t tag = block / L1_LINES;
    L1Line *l1_line = &cache->l1[index];

    if (l1_line->valid && l1_line->tag == tag) {
        stats_record(EVENT_L1_HIT);
        return l1_line;
    }

    stats_record(EVENT_L1_MISS);

    VictimEntry *match = NULL;
    for (uint32_t i = 0; i < VICTIM_BLOCKS; ++i) {
        if (cache->victim[i].valid && cache->victim[i].block_number == block) {
            match = &cache->victim[i];
            break;
        }
    }

    if (match != NULL) {
        stats_record(EVENT_VICTIM_HIT);

        if (l1_line->valid) {
            uint32_t old_l1_block = l1_line->tag * L1_LINES + index;
            bool old_l1_dirty = l1_line->dirty;
            uint8_t old_l1_data[BLOCK_SIZE];
            memcpy(old_l1_data, l1_line->data, BLOCK_SIZE);

            l1_line->valid = true;
            l1_line->dirty = match->dirty;
            l1_line->tag = tag;
            memcpy(l1_line->data, match->data, BLOCK_SIZE);

            match->valid = true;
            match->dirty = old_l1_dirty;
            match->block_number = old_l1_block;
            memcpy(match->data, old_l1_data, BLOCK_SIZE);
            match->last_used = ++cache->clock;
        } else {
            l1_line->valid = true;
            l1_line->dirty = match->dirty;
            l1_line->tag = tag;
            memcpy(l1_line->data, match->data, BLOCK_SIZE);

            match->valid = false;
            match->dirty = false;
        }

        return l1_line;
    }

    stats_record(EVENT_VICTIM_MISS);

    if (l1_line->valid) {
        VictimEntry *vtarget = NULL;
        for (uint32_t i = 0; i < VICTIM_BLOCKS; ++i) {
            if (!cache->victim[i].valid) {
                vtarget = &cache->victim[i];
                break;
            }
        }

        if (vtarget == NULL) {
            vtarget = &cache->victim[0];
            for (uint32_t i = 1; i < VICTIM_BLOCKS; ++i) {
                if (cache->victim[i].last_used < vtarget->last_used) {
                    vtarget = &cache->victim[i];
                }
            }
        }

        if (vtarget->valid && vtarget->dirty) {
            memory_write_block(vtarget->block_number * BLOCK_SIZE, vtarget->data);
        }

        vtarget->valid = true;
        vtarget->dirty = l1_line->dirty;
        vtarget->block_number = l1_line->tag * L1_LINES + index;
        memcpy(vtarget->data, l1_line->data, BLOCK_SIZE);
        vtarget->last_used = ++cache->clock;
    }

    memory_read_block(block * BLOCK_SIZE, l1_line->data);
    l1_line->valid = true;
    l1_line->dirty = false;
    l1_line->tag = tag;

    return l1_line;
}

uint8_t victim_read(Cache *cache, uint32_t address)
{
    stats_record(EVENT_CPU_READ);
    L1Line *line = victim_load_line(cache, address / BLOCK_SIZE);
    return line->data[address % BLOCK_SIZE];
}

void victim_write(Cache *cache, uint32_t address, uint8_t value)
{
    stats_record(EVENT_CPU_WRITE);
    L1Line *line = victim_load_line(cache, address / BLOCK_SIZE);
    line->data[address % BLOCK_SIZE] = value;
    line->dirty = true;
}

void victim_flush(Cache *cache)
{
    for (uint32_t i = 0; i < L1_LINES; ++i){
        L1Line *line = &cache->l1[i];
        if (line->valid && line->dirty) {
            uint32_t old_base = (line->tag * L1_LINES + i) * BLOCK_SIZE;
            memory_write_block(old_base, line->data);
            line->dirty = false;
        }
    }

    for (uint32_t i = 0; i < VICTIM_BLOCKS; ++i){
        VictimEntry *v = &cache->victim[i];
        if (v->valid && v->dirty) {
            memory_write_block(v->block_number * BLOCK_SIZE, v->data);
            v->dirty = false;
        }
    }
}
