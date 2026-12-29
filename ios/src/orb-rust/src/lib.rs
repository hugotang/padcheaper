//! Deterministic removal of the orbs already on a released board.
//! The solver owns routes, goals, hazard policy and all native state.

use std::mem::{offset_of, size_of};

const CELLS: usize = 42;
const GROUPS: usize = CELLS / 3;
const COLORS: u8 = 10;
const BASIC_COLORS: usize = 6;
const EMPTY: u8 = 255;
type Layout = [u8; CELLS];

// Keep these value types in sync with PHOrbRustSimulation.h. No borrowed
// buffers, native pointers, Rust enums or heap ownership cross this boundary.
#[repr(C)]
pub struct Board {
    spinner_mask: u64,
    locked_mask: u64,
    spinner_colors: u16,
    unmatchable_colors: u16,
    width: u8,
    height: u8,
    min_erase: u8,
    min_match: u8,
    types: Layout,
}

#[repr(C)]
pub struct Phase {
    groups: [u64; GROUPS],
    layouts: [Layout; GROUPS + 1],
    group_ends: [u8; GROUPS],
    waves: u8,
    shared_phases: u8,
    independent_phases: u8,
}

#[repr(C)]
struct PhaseSummary {
    first_wave_colors: u8,
    all_wave_colors: u8,
    pure_column_groups: [u8; BASIC_COLORS],
}

// v1 callers still receive exactly one Phase. v2 also returns the diagnostic
// counters from that same pass through the marked groups.
#[repr(C)]
pub struct PhaseResult {
    phase: Phase,
    summary: PhaseSummary,
}

const _: () = {
    assert!(size_of::<Board>() == 72 && offset_of!(Board, types) == 24);
    assert!(size_of::<Phase>() == 760 && offset_of!(Phase, group_ends) == 742);
    assert!(size_of::<PhaseSummary>() == 8 && offset_of!(PhaseSummary, pure_column_groups) == 2);
    assert!(size_of::<PhaseResult>() == 768 && offset_of!(PhaseResult, summary) == 760);
};

impl PhaseResult {
    // Every valid release, even a motionless one, has at least one phase.
    const INVALID: Self = Self {
        phase: Phase {
            groups: [0; GROUPS],
            layouts: [[EMPTY; CELLS]; GROUPS + 1],
            group_ends: [0; GROUPS],
            waves: 0,
            shared_phases: 0,
            independent_phases: 0,
        },
        summary: PhaseSummary {
            first_wave_colors: 0,
            all_wave_colors: 0,
            pure_column_groups: [0; BASIC_COLORS],
        },
    };
}

impl PhaseSummary {
    fn record(&mut self, cells: &Layout, group: u64, wave: usize, width: usize, height: usize) {
        let start = group.trailing_zeros() as usize;
        let color = usize::from(cells[start]);
        if color >= BASIC_COLORS {
            return;
        }
        self.all_wave_colors |= 1 << color;
        if wave != 0 {
            return;
        }
        self.first_wave_colors |= 1 << color;
        // Count only a full column that forms one exact removal group. An
        // unmarked neighbor of the same color does not belong to the group.
        let column = start % width;
        if group.count_ones() as usize == height
            && (0..height).all(|row| group & (1 << (row * width + column)) != 0)
        {
            self.pure_column_groups[color] += 1;
        }
    }
}

impl Board {
    fn valid(&self) -> bool {
        if !matches!((self.width, self.height), (5, 4) | (6, 5) | (7, 6)) {
            return false;
        }
        let size = usize::from(self.width * self.height);
        matches!(self.min_erase, 0 | 3..=7)
            && usize::from(self.min_match) <= size
            && (self.spinner_mask | self.locked_mask) >> size == 0
            && (self.spinner_colors | self.unmatchable_colors) < (1 << COLORS)
            && (self.spinner_mask == 0) == (self.spinner_colors == 0)
            && self.types[..size].iter().all(|&color| color < COLORS)
    }

    fn simulate(&self, independent_cell: i32, shared: u32, independent: u32) -> PhaseResult {
        if !self.valid() {
            return PhaseResult::INVALID;
        }
        let width = usize::from(self.width);
        let height = usize::from(self.height);
        let size = width * height;
        let dynamic = self.spinner_mask & !self.locked_mask;
        let target: u64 = match independent_cell {
            -1 => 0,
            cell if (0..size as i32).contains(&cell) && dynamic & (1 << cell) != 0 => 1 << cell,
            _ => return PhaseResult::INVALID,
        };
        let variants = self.spinner_colors.count_ones();
        let shared_phases = if dynamic == target { 1 } else { variants };
        let independent_phases = if target == 0 { 1 } else { variants };
        if shared >= shared_phases || independent >= independent_phases {
            return PhaseResult::INVALID;
        }

        // Unlocked spinners advance together from their observed colors. Only
        // a multi-take target can have an offset independent of the others.
        let mut cells = self.types;
        for (index, color) in cells[..size].iter_mut().enumerate() {
            let bit = 1u64 << index;
            if dynamic & bit == 0 {
                continue;
            }
            if self.spinner_colors & (1 << *color) == 0 {
                return PhaseResult::INVALID;
            }
            let steps = if bit == target { independent } else { shared };
            for _ in 0..steps {
                loop {
                    *color = (*color + 1) % COLORS;
                    if self.spinner_colors & (1 << *color) != 0 {
                        break;
                    }
                }
            }
        }

        let mut result = PhaseResult::INVALID;
        let phase = &mut result.phase;
        phase.shared_phases = shared_phases as u8;
        phase.independent_phases = independent_phases as u8;
        phase.layouts[0] = cells;
        let mut count = 0;
        // No new orbs enter the board. Every recorded group consumes at least
        // three cells, so both the group array and the wave array are bounded.
        for wave in 0..size / 3 {
            let mut pending = self.marked_runs(&cells);
            let mut erased = 0;
            while pending != 0 {
                let group = first_group(&cells, width, pending);
                pending &= !group;
                if group.count_ones() >= u32::from(self.min_match) {
                    phase.groups[count] = group;
                    result.summary.record(&cells, group, wave, width, height);
                    count += 1;
                    erased |= group;
                }
            }
            if erased == 0 {
                break;
            }
            fall(&mut cells, width, height, erased);
            phase.layouts[wave + 1] = cells;
            phase.group_ends[wave] = count as u8;
            phase.waves += 1;
        }
        result
    }

    fn marked_runs(&self, cells: &Layout) -> u64 {
        let width = usize::from(self.width);
        let height = usize::from(self.height);
        let minimum = usize::from(self.min_erase.max(3));
        let mut marked = 0;
        let mut scan = |start: usize, stride: usize, length: usize| {
            let mut begin = 0;
            while begin < length {
                let color = cells[start + begin * stride];
                let mut end = begin + 1;
                while end < length && cells[start + end * stride] == color {
                    end += 1;
                }
                if color != EMPTY
                    && end - begin >= minimum
                    && self.unmatchable_colors & (1 << color) == 0
                {
                    for position in begin..end {
                        marked |= 1u64 << (start + position * stride);
                    }
                }
                begin = end;
            }
        };
        for row in 0..height {
            scan(row * width, 1, width);
        }
        for column in 0..width {
            scan(column, width, height);
        }
        marked
    }
}

// Only marked cells of the same color join a group. Emit groups in order of
// their first row-major cell, including when two lines intersect.
fn first_group(cells: &Layout, width: usize, pending: u64) -> u64 {
    let start = pending.trailing_zeros() as usize;
    let mut frontier = 1u64 << start;
    let mut group = 0;
    while frontier != 0 {
        let index = frontier.trailing_zeros() as usize;
        let bit = 1u64 << index;
        frontier &= !bit;
        if cells[index] != cells[start] {
            continue;
        }
        group |= bit;
        let mut neighbors = (bit >> width) | (bit << width);
        if index % width != 0 {
            neighbors |= bit >> 1;
        }
        if index % width + 1 < width {
            neighbors |= bit << 1;
        }
        frontier |= neighbors & pending & !group;
    }
    group
}

fn fall(cells: &mut Layout, width: usize, height: usize, erased: u64) {
    for column in 0..width {
        let mut target = height;
        for row in (0..height).rev() {
            let index = row * width + column;
            if cells[index] == EMPTY || erased & (1 << index) != 0 {
                continue;
            }
            target -= 1;
            cells[target * width + column] = cells[index];
        }
        for row in 0..target {
            cells[row * width + column] = EMPTY;
        }
    }
}

#[no_mangle]
pub extern "C" fn ph_orb_simulate_phase_v1(
    board: Board,
    independent_cell: i32,
    shared: u32,
    independent: u32,
) -> Phase {
    ph_orb_simulate_phase_v2(board, independent_cell, shared, independent).phase
}

#[no_mangle]
pub extern "C" fn ph_orb_simulate_phase_v2(
    board: Board,
    independent_cell: i32,
    shared: u32,
    independent: u32,
) -> PhaseResult {
    std::panic::catch_unwind(|| board.simulate(independent_cell, shared, independent))
        .unwrap_or(PhaseResult::INVALID)
}
