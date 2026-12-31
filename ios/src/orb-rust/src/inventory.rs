//! Shared spinner supply and lower bounds for fixed-color goals before a move.

use super::{Board, BASIC_COLORS, CELLS, COLORS, GROUPS};
use std::mem::{offset_of, size_of};

const MAX_GOALS: usize = 6;
const COMBO: u8 = 0;
const DISTINCT_COLORS: u8 = 1;
const MATCH: u8 = 2;
const L: u8 = 3;
const CROSS: u8 = 4;
const T: u8 = 5;
const SQUARE: u8 = 6;
const ROW: u8 = 7;
const COLUMN: u8 = 8;
const FOUR: u8 = 9;
const EXACT: u8 = 10;
const PURE_COLUMN: u8 = 11;

#[repr(C)]
struct Goal {
    kind: u8,
    colors: u8,
    count: u8,
    length: u8,
}

#[repr(C)]
pub struct InventoryGoals {
    count: u8,
    bonus_first_wave: u8,
    items: [Goal; MAX_GOALS],
}

// A request can demand more orbs than fit on the board, even more than 255.
#[repr(C)]
#[derive(Clone, Copy, Default)]
struct Color {
    minimum: u32,
    maximum: u32,
    shape_orbs: u32,
    groups: u32,
    orbs: u32,
}

#[repr(C)]
#[derive(Default)]
pub struct Inventory {
    shared_phases: u32,
    colors: [Color; BASIC_COLORS],
}

const _: () = {
    assert!(size_of::<Goal>() == 4 && offset_of!(Goal, colors) == 1);
    assert!(offset_of!(Goal, count) == 2 && offset_of!(Goal, length) == 3);
    assert!(size_of::<InventoryGoals>() == 26 && offset_of!(InventoryGoals, items) == 2);
    assert!(size_of::<Color>() == 20 && offset_of!(Color, shape_orbs) == 8);
    assert!(offset_of!(Color, groups) == 12 && offset_of!(Color, orbs) == 16);
    assert!(size_of::<Inventory>() == 124 && offset_of!(Inventory, colors) == 4);
};

impl Goal {
    fn valid(&self) -> bool {
        if self.count == 0 || usize::from(self.count) > GROUPS {
            return false;
        }
        if self.kind == COMBO {
            return self.colors == 0 && self.length == 0;
        }
        if self.colors == 0 || self.colors >= 1 << BASIC_COLORS {
            return false;
        }
        match self.kind {
            DISTINCT_COLORS => {
                self.length == 0 && u32::from(self.count) <= self.colors.count_ones()
            }
            MATCH | EXACT => (3..=CELLS).contains(&usize::from(self.length)),
            L | CROSS | T | SQUARE | ROW | COLUMN | FOUR | PURE_COLUMN => self.length == 0,
            _ => false,
        }
    }
}

impl InventoryGoals {
    fn checked_items(&self) -> Option<&[Goal]> {
        if self.bonus_first_wave > 1 {
            return None;
        }
        let goals = self.items.get(..usize::from(self.count))?;
        for (index, goal) in goals.iter().enumerate() {
            let duplicate = goals[..index].iter().any(|other| {
                other.kind == goal.kind
                    && other.colors == goal.colors
                    && other.length == goal.length
            });
            if !goal.valid() || duplicate {
                return None;
            }
        }
        Some(goals)
    }
}

impl Color {
    fn demand(&mut self, board: &Board, goals: &[Goal], color: usize, bonus_first_wave: bool) {
        let mut shapes = [0u32; CELLS + 1];
        let mut exact = [0u32; CELLS + 1];
        let mut at_least = [0u32; CELLS + 1];
        let mut rows = 0u32;
        let mut columns = 0u32;
        let mut strict_columns = 0u32;
        for goal in goals.iter().filter(|goal| goal.colors == 1 << color) {
            let count = u32::from(goal.count);
            match goal.kind {
                MATCH => at_least[usize::from(goal.length)] = count,
                EXACT => exact[usize::from(goal.length)] = count,
                FOUR => shapes[4] += count,
                L | CROSS | T => shapes[5] += count,
                SQUARE => shapes[9] += count,
                ROW => rows = count,
                COLUMN | PURE_COLUMN => {
                    columns = columns.max(count);
                    if goal.kind == PURE_COLUMN || bonus_first_wave {
                        strict_columns = strict_columns.max(count);
                    }
                }
                _ => (),
            }
        }

        // A line can be part of a larger group, but a marked branch needs
        // at least two extra orbs. Squares and short shapes remain separate.
        let line_groups = |length: usize, count: u32| {
            let short_shapes = if length <= 5 { shapes[5] } else { 0 };
            count + shapes[9] + short_shapes + exact[length + 1].saturating_sub(shapes[length + 1])
        };
        let width = usize::from(board.width);
        let height = usize::from(board.height);
        self.shape_orbs = 4 * shapes[4] + 5 * shapes[5] + 9 * shapes[9];
        if rows != 0 {
            at_least[width] = at_least[width].max(line_groups(width, rows));
            self.shape_orbs += u32::from(board.width) * rows;
        }
        if columns != 0 {
            at_least[height] = at_least[height].max(line_groups(height, columns));
            // A vertical four may also cover a column on a 5x4 board.
            let shared = if height == 4 { shapes[4] } else { 0 };
            if rows != 0 {
                let intersection = width + height - 1;
                self.shape_orbs += u32::from(board.height) - 1;
                at_least[intersection] = at_least[intersection].max(1);
            } else {
                self.shape_orbs += u32::from(board.height) * columns.saturating_sub(shared);
            }
            shapes[height] += strict_columns.saturating_sub(shared);
        }

        // An exact length can reuse an equal-sized shape. Count longer groups
        // first so they also satisfy every applicable shorter minimum.
        let group_minimum = u32::from(board.min_erase.max(3).max(board.min_match));
        for length in (3..=CELLS).rev() {
            let count = shapes[length]
                .max(exact[length])
                .max(at_least[length].saturating_sub(self.groups));
            self.groups += count;
            self.orbs += count * (length as u32).max(group_minimum);
        }
    }
}

fn inventory(board: &Board, request: &InventoryGoals) -> Option<Inventory> {
    if !board.valid() {
        return None;
    }
    let goals = request.checked_items()?;
    let dynamic = board.spinner_mask & !board.locked_mask;
    let size = usize::from(board.width * board.height);
    let mut fixed = [0u32; BASIC_COLORS];
    let mut rotating = [0u32; COLORS as usize];
    let enabled = |color: usize| board.spinner_colors & (1 << color) != 0;
    for (index, &orb) in board.types[..size].iter().enumerate() {
        let color = usize::from(orb);
        if dynamic & (1 << index) != 0 {
            if !enabled(color) {
                return None;
            }
            rotating[color] += 1;
        } else if color < BASIC_COLORS {
            fixed[color] += 1;
        }
    }

    // Shared rotation permutes the histogram of unlocked spinners. Each
    // enabled color receives every bin once, including empty and hazard bins.
    let bins = (0..rotating.len())
        .filter(|&c| enabled(c))
        .map(|c| rotating[c]);
    let minimum = bins.clone().min().unwrap_or(0);
    let maximum = bins.max().unwrap_or(0);
    let mut colors = [Color::default(); BASIC_COLORS];
    for (color, entry) in colors.iter_mut().enumerate() {
        entry.minimum = fixed[color] + if enabled(color) { minimum } else { 0 };
        entry.maximum = fixed[color] + if enabled(color) { maximum } else { 0 };
        entry.demand(board, goals, color, request.bonus_first_wave != 0);
    }
    let shared_phases = if dynamic == 0 {
        1
    } else {
        board.spinner_colors.count_ones()
    };
    Some(Inventory {
        shared_phases,
        colors,
    })
}

#[no_mangle]
pub extern "C" fn ph_orb_inventory_v1(board: Board, goals: InventoryGoals) -> Inventory {
    std::panic::catch_unwind(|| inventory(&board, &goals))
        .ok()
        .flatten()
        .unwrap_or_default()
}
