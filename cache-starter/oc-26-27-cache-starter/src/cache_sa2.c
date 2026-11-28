/* STUDENT FILE: Part 2 - Two-way set-associative cache.
 * Implement only this mode here; cache.c supplies initialization/dispatch.
 * Keep helpers static and in this file. Do not call another student module.
 * Record CPU and lookup events through stats_record(). Memory transfers
 * record their own events automatically; never record those twice.
 */
#include "cache_impl.h"
#include "memory.h"
#include "stats.h"

static L1Line *sa2_load_line(Cache *cache, uint32_t block)
{
    uint32_t num_sets = L1_LINES / 2;
    uint32_t set = block % num_sets;
    uint32_t tag = block / num_sets;
    L1Line *way0 = &cache->l1[2 * set];
    L1Line *way1 = &cache->l1[2 * set + 1];

    if (way0->valid && way0->tag == tag) {
        stats_record(EVENT_L1_HIT);
        way0->last_used = ++cache->clock;
        return way0;
    }
    if (way1->valid && way1->tag == tag) {
        stats_record(EVENT_L1_HIT);
        way1->last_used = ++cache->clock;
        return way1;
    }

    stats_record(EVENT_L1_MISS);

    L1Line *target;
    if (!way0->valid) {
        target = way0;
    } else if (!way1->valid) {
        target = way1;
    } else {
        target = (way0->last_used <= way1->last_used) ? way0 : way1;
    }

    if (target->valid && target->dirty) {
        uint32_t old_base = (target->tag * num_sets + set) * BLOCK_SIZE;
        memory_write_block(old_base, target->data);
    }

    memory_read_block(block * BLOCK_SIZE, target->data);
    target->valid = true;
    target->dirty = false;
    target->tag = tag;
    target->last_used = ++cache->clock;

    return target;
}

uint8_t sa2_read(Cache *cache, uint32_t address)
{
    stats_record(EVENT_CPU_READ);
    L1Line *line = sa2_load_line(cache, address / BLOCK_SIZE);
    return line->data[address % BLOCK_SIZE];
}

void sa2_write(Cache *cache, uint32_t address, uint8_t value)
{
    stats_record(EVENT_CPU_WRITE);
    L1Line *line = sa2_load_line(cache, address / BLOCK_SIZE);
    line->data[address % BLOCK_SIZE] = value;
    line->dirty = true;
}

void sa2_flush(Cache *cache)
{
    uint32_t num_sets = L1_LINES / 2;
    for (uint32_t set = 0; set < num_sets; ++set) {
        for (uint32_t way = 0; way < 2; ++way){
            L1Line *line = &cache->l1[2 * set + way];
            if (line->valid && line->dirty){
                uint32_t old_base = (line->tag * num_sets + set) * BLOCK_SIZE;
                memory_write_block(old_base, line->data);
                line->dirty = false;
            }
        }
    }
}
