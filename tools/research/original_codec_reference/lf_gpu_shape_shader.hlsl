// Original standalone GPU-shaped LF inverse research; no provider execution,
// product dispatch, real-device or timing claim. Explicit 32-bit stages.
#ifndef FLITZ_LF_LANES
#error FLITZ_LF_LANES must be 128 or 256
#endif
#if FLITZ_LF_LANES != 128 && FLITZ_LF_LANES != 256
#error Invalid FLITZ_LF_LANES
#endif
#ifndef FLITZ_LF_STAGE
#error FLITZ_LF_STAGE must be 1 through 8
#endif
#if FLITZ_LF_STAGE < 1 || FLITZ_LF_STAGE > 8
#error Invalid FLITZ_LF_STAGE
#endif

static const uint kAlphabet = 257u;
static const uint kMaximum = 65536u;
static const uint kPoison = 0xffffffffu;
static const uint kClean = 0u;
static const uint kControl = 1u;
static const uint kInput = 2u;
static const uint kUpstream = 3u;
static const uint kPrefix = 4u;
static const uint kRecurrence = 5u;
static const uint kOwnership = 6u;

cbuffer LfControl : register(b0) {
    uint count;
    uint primary;
    uint row_count;
    uint lane_count;
    uint tile_count;
    uint hist_entries;
    uint sort_tiles;
    uint sort_entries;
    uint round_count;
    uint round_index;
    uint stage_index;
    uint reserved_zero;
};

bool valid_control() {
    if (count == 0u || count > kMaximum || primary == 0u || primary > count ||
        lane_count != (uint)FLITZ_LF_LANES || stage_index != (uint)FLITZ_LF_STAGE ||
        reserved_zero != 0u) {
        return false;
    }
    const uint rows = count + 1u;
    const uint tiles = (rows + FLITZ_LF_LANES - 1u) / FLITZ_LF_LANES;
    const uint rank_tiles = (count + FLITZ_LF_LANES - 1u) / FLITZ_LF_LANES;
    uint rounds = 0u;
    for (uint reach = 1u; reach < count; reach *= 2u) {
        ++rounds;
    }
    if (row_count != rows || tile_count != tiles || hist_entries != tiles * kAlphabet ||
        sort_tiles != rank_tiles || sort_entries != rank_tiles * 16u ||
        round_count != rounds) {
        return false;
    }
#if FLITZ_LF_STAGE == 5
    return round_index < rounds;
#else
    return round_index == 0u;
#endif
}

bool valid_group(uint3 group_id, uint groups) {
    return group_id.y == 0u && group_id.z == 0u && group_id.x < groups;
}

bool dimension_match(uint actual_count, uint actual_stride, uint expected_count, uint expected_stride) {
    return actual_count == expected_count && actual_stride == expected_stride;
}

// Both out parameters from GetDimensions are consumed, and every declared
// immutable SRV or unique UAV must be admitted by the exact stage host roster.
#define LF_DIM(role, extent, stride) \
    { uint elements, bytes; role.GetDimensions(elements, bytes); \
      valid = valid && dimension_match(elements, bytes, extent, stride); }

uint active_rows(uint tile) {
    const uint start = tile * FLITZ_LF_LANES;
    return min(row_count - start, (uint)FLITZ_LF_LANES);
}

uint table_at(uint tile, uint bin) {
    return tile * kAlphabet + bin;
}

bool add_bounded(uint a, uint b, uint limit, out uint result) {
    result = 0u;
    if (a > limit) {
        return false;
    }
    if (b > limit - a) {
        return false;
    }
    result = a + b;
    return true;
}

#if FLITZ_LF_STAGE == 1
StructuredBuffer<uint> col : register(t0);
RWStructuredBuffer<uint> symbol : register(u0);
RWStructuredBuffer<uint> local_rank : register(u1);
RWStructuredBuffer<uint> histogram : register(u2);
RWStructuredBuffer<uint> tile_state : register(u3);

groupshared uint shared_symbol[FLITZ_LF_LANES];
groupshared uint shared_bad[FLITZ_LF_LANES];

[numthreads(FLITZ_LF_LANES, 1, 1)]
void main(uint3 group_id : SV_GroupID, uint lane : SV_GroupIndex) {
    uint state_count, state_stride;
    tile_state.GetDimensions(state_count, state_stride);
    const bool owns_status = valid_control() && valid_group(group_id, tile_count) &&
                             dimension_match(state_count, state_stride, tile_count, 4u);
    bool valid = owns_status;
    LF_DIM(col, count, 4u);
    LF_DIM(symbol, row_count, 4u);
    LF_DIM(local_rank, row_count, 4u);
    LF_DIM(histogram, hist_entries, 4u);
    if (!valid) {
        if (lane == 0u && owns_status) {
            tile_state[group_id.x] = kControl;
        }
        return;
    }
    const uint tile = group_id.x;
    const uint active = active_rows(tile);
    const uint row = tile * FLITZ_LF_LANES + lane;
    uint s = kPoison;
    uint bad = 0u;
    if (lane < active) {
        if (row == primary) {
            s = 0u;
        } else {
            const uint j = row - (uint)(row > primary);
            if (j >= count) {
                bad = 1u;
            } else {
                const uint byte_value = col[j];
                if (byte_value > 255u) {
                    bad = 1u;
                } else {
                    s = byte_value + 1u;
                }
            }
        }
    }
    shared_symbol[lane] = s;
    shared_bad[lane] = bad;
    GroupMemoryBarrierWithGroupSync();
    for (uint stride = FLITZ_LF_LANES / 2u; stride != 0u; stride /= 2u) {
        if (lane < stride) {
            shared_bad[lane] |= shared_bad[lane + stride];
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (shared_bad[0] != 0u) {
        if (lane == 0u) {
            tile_state[tile] = kInput;
        }
        return;
    }
    if (lane < active) {
        uint before = 0u;
        for (uint j = 0u; j < lane; ++j) {
            before += (uint)(shared_symbol[j] == s);
        }
        symbol[row] = s;
        local_rank[row] = before;
    }
    for (uint bin = lane; bin < kAlphabet; bin += FLITZ_LF_LANES) {
        uint frequency = 0u;
        for (uint j = 0u; j < active; ++j) {
            frequency += (uint)(shared_symbol[j] == bin);
        }
        histogram[table_at(tile, bin)] = frequency;
    }
    AllMemoryBarrierWithGroupSync();
    if (lane == 0u) {
        tile_state[tile] = kClean;
    }
}

#elif FLITZ_LF_STAGE == 2
StructuredBuffer<uint> histogram : register(t0);
StructuredBuffer<uint> tile_state : register(t1);
RWStructuredBuffer<uint> prefix : register(u0);
RWStructuredBuffer<uint> totals : register(u1);
RWStructuredBuffer<uint> bin_state : register(u2);

[numthreads(FLITZ_LF_LANES, 1, 1)]
void main(uint3 group_id : SV_GroupID, uint lane : SV_GroupIndex) {
    uint state_count, state_stride;
    bin_state.GetDimensions(state_count, state_stride);
    const bool owns_status = valid_control() && valid_group(group_id, kAlphabet) &&
                             dimension_match(state_count, state_stride, kAlphabet, 4u);
    bool valid = owns_status;
    LF_DIM(histogram, hist_entries, 4u);
    LF_DIM(tile_state, tile_count, 4u);
    LF_DIM(prefix, hist_entries, 4u);
    LF_DIM(totals, kAlphabet, 4u);
    if (lane != 0u) {
        return;
    }
    if (!valid) {
        if (owns_status) {
            bin_state[group_id.x] = kControl;
        }
        return;
    }
    const uint bin = group_id.x;
    uint running = 0u;
    for (uint tile = 0u; tile < tile_count; ++tile) {
        if (tile_state[tile] != kClean) {
            bin_state[bin] = kUpstream;
            return;
        }
        const uint idx = table_at(tile, bin);
        const uint frequency = histogram[idx];
        uint next;
        if (frequency > active_rows(tile) ||
            !add_bounded(running, frequency, row_count, next)) {
            bin_state[bin] = kPrefix;
            return;
        }
        prefix[idx] = running;
        running = next;
    }
    totals[bin] = running;
    bin_state[bin] = kClean;
}

#elif FLITZ_LF_STAGE == 3
StructuredBuffer<uint> totals : register(t0);
StructuredBuffer<uint> bin_state : register(t1);
RWStructuredBuffer<uint> bases : register(u0);
RWStructuredBuffer<uint> global_state : register(u1);

[numthreads(FLITZ_LF_LANES, 1, 1)]
void main(uint3 group_id : SV_GroupID, uint lane : SV_GroupIndex) {
    uint state_count, state_stride;
    global_state.GetDimensions(state_count, state_stride);
    const bool owns_status = valid_control() && valid_group(group_id, 1u) &&
                             dimension_match(state_count, state_stride, 1u, 4u);
    bool valid = owns_status;
    LF_DIM(totals, kAlphabet, 4u);
    LF_DIM(bin_state, kAlphabet, 4u);
    LF_DIM(bases, kAlphabet, 4u);
    if (lane != 0u) {
        return;
    }
    if (!valid) {
        if (owns_status) {
            global_state[0] = kControl;
        }
        return;
    }
    uint running = 0u;
    for (uint bin = 0u; bin < kAlphabet; ++bin) {
        if (bin_state[bin] != kClean) {
            global_state[0] = kUpstream;
            return;
        }
        const uint frequency = totals[bin];
        uint next;
        if ((bin == 0u && frequency != 1u) ||
            !add_bounded(running, frequency, row_count, next)) {
            global_state[0] = kPrefix;
            return;
        }
        bases[bin] = running;
        running = next;
    }
    if (running != row_count) {
        global_state[0] = kPrefix;
        return;
    }
    global_state[0] = kClean;
}

#elif FLITZ_LF_STAGE == 4 || FLITZ_LF_STAGE == 6
StructuredBuffer<uint> col : register(t0);
StructuredBuffer<uint> symbol : register(t1);
StructuredBuffer<uint> local_rank : register(t2);
StructuredBuffer<uint> histogram : register(t3);
StructuredBuffer<uint> prefix : register(t4);
StructuredBuffer<uint> totals : register(t5);
StructuredBuffer<uint> bases : register(t6);
StructuredBuffer<uint> tile_state : register(t7);
StructuredBuffer<uint> bin_state : register(t8);
StructuredBuffer<uint> global_state : register(t9);

#if FLITZ_LF_STAGE == 4
RWStructuredBuffer<uint2> node_a : register(u0);
RWStructuredBuffer<uint> jump_a : register(u1);
#else
StructuredBuffer<uint2> current_node : register(t10);
StructuredBuffer<uint> current_jump : register(t11);
RWStructuredBuffer<uint> rank_values : register(u0);
RWStructuredBuffer<uint> initial_order : register(u1);
RWStructuredBuffer<uint> proof_state : register(u2);
#endif

bool original_link(uint row, out uint s, out uint link) {
    s = kPoison;
    link = 0u;
    if (row >= row_count || global_state[0] != kClean) {
        return false;
    }
    uint expected;
    if (row == primary) {
        expected = 0u;
    } else {
        const uint j = row - (uint)(row > primary);
        if (j >= count) {
            return false;
        }
        const uint byte_value = col[j];
        if (byte_value > 255u) {
            return false;
        }
        expected = byte_value + 1u;
    }
    s = symbol[row];
    if (s != expected || s >= kAlphabet) {
        return false;
    }
    const uint tile = row / FLITZ_LF_LANES;
    if (tile >= tile_count) {
        return false;
    }
    if (tile_state[tile] != kClean || bin_state[s] != kClean) {
        return false;
    }
    const uint idx = table_at(tile, s);
    if (idx >= hist_entries) {
        return false;
    }
    const uint frequency = histogram[idx];
    const uint local = local_rank[row];
    if (frequency > active_rows(tile) || local >= frequency) {
        return false;
    }
    uint before;
    if (!add_bounded(prefix[idx], local, row_count, before)) {
        return false;
    }
    if (totals[s] > row_count || before >= totals[s]) {
        return false;
    }
    if (!add_bounded(bases[s], before, row_count, link)) {
        return false;
    }
    return link < row_count && (row != primary || link == 0u);
}

[numthreads(FLITZ_LF_LANES, 1, 1)]
void main(uint3 group_id : SV_GroupID, uint lane : SV_GroupIndex) {
    uint state_count, state_stride;
#if FLITZ_LF_STAGE == 4
    jump_a.GetDimensions(state_count, state_stride);
#else
    proof_state.GetDimensions(state_count, state_stride);
#endif
    const bool owns_status = valid_control() && valid_group(group_id, tile_count) &&
                             dimension_match(state_count, state_stride, row_count, 4u);
    bool valid = owns_status;
    LF_DIM(col, count, 4u);
    LF_DIM(symbol, row_count, 4u);
    LF_DIM(local_rank, row_count, 4u);
    LF_DIM(histogram, hist_entries, 4u);
    LF_DIM(prefix, hist_entries, 4u);
    LF_DIM(totals, kAlphabet, 4u);
    LF_DIM(bases, kAlphabet, 4u);
    LF_DIM(tile_state, tile_count, 4u);
    LF_DIM(bin_state, kAlphabet, 4u);
    LF_DIM(global_state, 1u, 4u);
#if FLITZ_LF_STAGE == 4
    LF_DIM(node_a, row_count, 8u);
#else
    LF_DIM(current_node, row_count, 8u);
    LF_DIM(current_jump, row_count, 4u);
    LF_DIM(rank_values, count, 4u);
    LF_DIM(initial_order, count, 4u);
#endif
    if (!owns_status) {
        return;
    }
    const uint row = group_id.x * FLITZ_LF_LANES + lane;
    if (row >= row_count) {
        return;
    }
    if (!valid) {
#if FLITZ_LF_STAGE == 4
        jump_a[row] = kControl;
#else
        proof_state[row] = kControl;
#endif
        return;
    }
    uint s, link;
#if FLITZ_LF_STAGE == 4
    if (!original_link(row, s, link)) {
        node_a[row] = uint2(row, 0u);
        jump_a[row] = kInput;
        return;
    }
    node_a[row] = row == primary ? uint2(row, 0u) : uint2(link, 1u);
    jump_a[row] = kClean;
#else
    if (!original_link(row, s, link) || current_jump[row] != kClean) {
        proof_state[row] = kUpstream;
        return;
    }
    const uint2 node = current_node[row];
    if (node.x != primary) {
        proof_state[row] = kRecurrence;
        return;
    }
    if (row == primary) {
        proof_state[row] = (node.y == 0u && s == 0u && link == 0u) ? kClean : kRecurrence;
        return;
    }
    if (node.y == 0u || node.y > count || s == 0u || link >= row_count) {
        proof_state[row] = kRecurrence;
        return;
    }
    if (current_jump[link] != kClean) {
        proof_state[row] = kUpstream;
        return;
    }
    const uint successor = current_node[link].y;
    if (successor >= count || node.y != successor + 1u) {
        proof_state[row] = kRecurrence;
        return;
    }
    const uint j = row - (uint)(row > primary);
    if (j >= count) {
        proof_state[row] = kOwnership;
        return;
    }
    rank_values[j] = node.y - 1u;
    initial_order[j] = j;
    proof_state[row] = kClean;
#endif
}

#elif FLITZ_LF_STAGE == 5
StructuredBuffer<uint2> front_node : register(t0);
StructuredBuffer<uint> front_jump : register(t1);
RWStructuredBuffer<uint2> back_node : register(u0);
RWStructuredBuffer<uint> back_jump : register(u1);

static const uint kBadStatus = 1u;
static const uint kFirstLink = 2u;
static const uint kFirstDistance = 3u;
static const uint kJumpUpstream = 4u;
static const uint kSecondLink = 5u;
static const uint kSecondDistance = 6u;

void refuse_jump(uint row, uint reason) {
    back_node[row] = uint2(row, 0u);
    back_jump[row] = reason;
}

[numthreads(FLITZ_LF_LANES, 1, 1)]
void main(uint3 group_id : SV_GroupID, uint lane : SV_GroupIndex) {
    uint state_count, state_stride;
    back_jump.GetDimensions(state_count, state_stride);
    const bool owns_status = valid_control() && valid_group(group_id, tile_count) &&
                             dimension_match(state_count, state_stride, row_count, 4u);
    bool valid = owns_status;
    LF_DIM(front_node, row_count, 8u);
    LF_DIM(front_jump, row_count, 4u);
    LF_DIM(back_node, row_count, 8u);
    if (!owns_status) {
        return;
    }
    const uint row = group_id.x * FLITZ_LF_LANES + lane;
    if (row >= row_count) {
        return;
    }
    if (!valid) {
        back_jump[row] = kPoison;
        return;
    }
    const uint first_status = front_jump[row];
    if (first_status > kSecondDistance) {
        refuse_jump(row, kBadStatus);
        return;
    }
    if (first_status != kClean) {
        refuse_jump(row, first_status);
        return;
    }
    const uint2 one = front_node[row];
    if (one.x >= row_count) {
        refuse_jump(row, kFirstLink);
        return;
    }
    if (one.y > count) {
        refuse_jump(row, kFirstDistance);
        return;
    }
    const uint second_status = front_jump[one.x];
    if (second_status > kSecondDistance) {
        refuse_jump(row, kBadStatus);
        return;
    }
    if (second_status != kClean) {
        refuse_jump(row, kJumpUpstream);
        return;
    }
    const uint2 two = front_node[one.x];
    if (two.x >= row_count) {
        refuse_jump(row, kSecondLink);
        return;
    }
    if (two.y > count - one.y) {
        refuse_jump(row, kSecondDistance);
        return;
    }
    back_node[row] = uint2(two.x, one.y + two.y);
    back_jump[row] = kClean;
}

#elif FLITZ_LF_STAGE == 7 || FLITZ_LF_STAGE == 8
StructuredBuffer<uint> rank_values : register(t0);
StructuredBuffer<uint> sorted_order : register(t1);
StructuredBuffer<uint> symbol : register(t2);
StructuredBuffer<uint2> current_node : register(t3);
StructuredBuffer<uint> current_jump : register(t4);
StructuredBuffer<uint> proof_state : register(t5);

#if FLITZ_LF_STAGE == 7
RWStructuredBuffer<uint> owner_state : register(u0);
#else
StructuredBuffer<uint> owner_state : register(t6);
RWStructuredBuffer<uint> out_bytes : register(u0);
RWStructuredBuffer<uint> gather_state : register(u1);
#endif

bool exact_owner(uint position, out uint value) {
    value = kPoison;
    if (position >= count) {
        return false;
    }
    const uint j = sorted_order[position];
    if (j >= count) {
        return false;
    }
    if (rank_values[j] != position) {
        return false;
    }
    const uint row = j + (uint)(j >= primary);
    if (row >= row_count || row == primary) {
        return false;
    }
    if (current_jump[row] != kClean || proof_state[row] != kClean) {
        return false;
    }
    const uint2 node = current_node[row];
    if (node.x != primary || node.y != position + 1u) {
        return false;
    }
    const uint s = symbol[row];
    if (s == 0u || s >= kAlphabet) {
        return false;
    }
    value = s - 1u;
    return true;
}

[numthreads(FLITZ_LF_LANES, 1, 1)]
void main(uint3 group_id : SV_GroupID, uint lane : SV_GroupIndex) {
    uint state_count, state_stride;
#if FLITZ_LF_STAGE == 7
    owner_state.GetDimensions(state_count, state_stride);
#else
    gather_state.GetDimensions(state_count, state_stride);
#endif
    const bool owns_status = valid_control() && valid_group(group_id, sort_tiles) &&
                             dimension_match(state_count, state_stride, count, 4u);
    bool valid = owns_status;
    LF_DIM(rank_values, count, 4u);
    LF_DIM(sorted_order, count, 4u);
    LF_DIM(symbol, row_count, 4u);
    LF_DIM(current_node, row_count, 8u);
    LF_DIM(current_jump, row_count, 4u);
    LF_DIM(proof_state, row_count, 4u);
#if FLITZ_LF_STAGE == 8
    LF_DIM(owner_state, count, 4u);
    LF_DIM(out_bytes, count, 4u);
#endif
    if (!owns_status) {
        return;
    }
    const uint position = group_id.x * FLITZ_LF_LANES + lane;
    if (position >= count) {
        return;
    }
    if (!valid) {
#if FLITZ_LF_STAGE == 7
        owner_state[position] = kControl;
#else
        gather_state[position] = kControl;
#endif
        return;
    }
#if FLITZ_LF_STAGE == 8
    if (owner_state[position] != kClean) {
        gather_state[position] = kUpstream;
        return;
    }
#endif
    uint value;
    if (!exact_owner(position, value)) {
#if FLITZ_LF_STAGE == 7
        owner_state[position] = kOwnership;
#else
        gather_state[position] = kOwnership;
#endif
        return;
    }
#if FLITZ_LF_STAGE == 7
    owner_state[position] = kClean;
#else
    out_bytes[position] = value;
    gather_state[position] = kClean;
#endif
}
#endif
#undef LF_DIM
