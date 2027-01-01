//! Frame reservations for a frozen sequence of exchanges at one spinner.

use super::{BASIC_COLORS, COLORS};
use std::mem::{offset_of, size_of};

const MAX_EXCHANGES: usize = 6;
const MAX_MOVES: u8 = 48;

#[repr(C)]
struct Exchange {
    entry: u8,
    exit: u8,
    take: u8,
    leave: u8,
}

#[repr(C)]
pub struct FishingTiming {
    remaining_frames: u32,
    frames_per_move: u32,
    settle_frames_per_wait: u32,
    input_and_capture_frames: u32,
    spinner_period_frames: u16,
    minimum_take_countdown: u16,
    spinner_colors: u16,
    moves: u8,
    exchange_count: u8,
    exchanges: [Exchange; MAX_EXCHANGES],
}

#[repr(C)]
#[derive(Default)]
pub struct Reservation {
    waits: [u32; MAX_EXCHANGES],
    move_frames: u32,
    take_wait_frames: u32,
    settle_frames: u32,
    required_frames: u32,
    fits: u32,
}

const _: () = {
    assert!(size_of::<Exchange>() == 4 && offset_of!(Exchange, exit) == 1);
    assert!(offset_of!(Exchange, take) == 2 && offset_of!(Exchange, leave) == 3);
    assert!(size_of::<FishingTiming>() == 48 && offset_of!(FishingTiming, exchanges) == 24);
    assert!(offset_of!(FishingTiming, spinner_period_frames) == 16);
    assert!(
        offset_of!(FishingTiming, spinner_colors) == 20 && offset_of!(FishingTiming, moves) == 22
    );
    assert!(size_of::<Reservation>() == 44 && offset_of!(Reservation, move_frames) == 24);
    assert!(offset_of!(Reservation, required_frames) == 36 && offset_of!(Reservation, fits) == 40);
};

impl FishingTiming {
    fn checked_exchanges(&self) -> Option<&[Exchange]> {
        if !(1..=MAX_MOVES).contains(&self.moves)
            || self.exchange_count == 0
            || self.remaining_frames == 0
            || self.frames_per_move == 0
            || self.settle_frames_per_wait == 0
            || self.input_and_capture_frames == 0
            || self.minimum_take_countdown == 0
            || self.minimum_take_countdown > self.spinner_period_frames
            || self.spinner_colors >= 1 << BASIC_COLORS
            || self.spinner_colors.count_ones() < 2
        {
            return None;
        }
        let exchanges = self.exchanges.get(..usize::from(self.exchange_count))?;
        let mut last_exit = 0;
        for exchange in exchanges {
            if exchange.entry <= last_exit
                || exchange.exit != exchange.entry.checked_add(1)?
                || exchange.exit > self.moves
                || usize::from(exchange.take) >= BASIC_COLORS
            {
                return None;
            }
            last_exit = exchange.exit;
        }
        Some(exchanges)
    }

    // Position in the native order, ignoring disabled colors.
    fn rank(&self, color: u8) -> u32 {
        (self.spinner_colors & ((1u16 << color) - 1)).count_ones()
    }

    fn reserve(&self) -> Option<Reservation> {
        let exchanges = self.checked_exchanges()?;
        let mut taken = 0u16;
        let mut returned = 0u16;
        for exchange in exchanges {
            taken |= 1u16 << exchange.take;
            returned |= 1u16.checked_shl(u32::from(exchange.leave))?;
        }
        if taken & returned != 0 || (taken | returned) & !self.spinner_colors != 0 {
            return None;
        }
        let period = u32::from(self.spinner_period_frames);
        let minimum = u32::from(self.minimum_take_countdown);
        let variants = self.spinner_colors.count_ones();
        let upper = (variants - 1) * period + minimum + 1;
        let mut waits = [0; MAX_EXCHANGES];
        waits[0] = upper;

        // Only use the donor when the return fits even the earliest closing
        // window. A displaced orb can skip ticks while settling.
        for (pair, wait) in exchanges.windows(2).zip(&mut waits[1..]) {
            let ticks = (variants + self.rank(pair[1].take) - self.rank(pair[0].leave)) % variants;
            let return_moves = u32::from(pair[1].entry - pair[0].exit);
            let travel = return_moves.checked_mul(self.frames_per_move)?;
            *wait = if travel.checked_add(minimum)? < ticks * period {
                ticks * period + 1
            } else {
                upper
            };
        }
        self.budget(waits)
    }

    fn reserve_hazards(&self, masks: [u8; 2]) -> Option<Reservation> {
        let exchanges = self.checked_exchanges()?;
        if exchanges.len() > masks.len() || (exchanges.len() == 1 && masks[1] != 0) {
            return None;
        }
        let period = u32::from(self.spinner_period_frames);
        let minimum = u32::from(self.minimum_take_countdown);
        let variants = self.spinner_colors.count_ones();
        let mut waits = [0; MAX_EXCHANGES];
        for (i, exchange) in exchanges.iter().enumerate() {
            let mask = u16::from(masks[i]);
            if !(BASIC_COLORS as u8..COLORS).contains(&exchange.leave)
                || mask & !self.spinner_colors != 0
                || mask & (1 << exchange.take) == 0
            {
                return None;
            }
            // Consecutive acceptable ranks bound every missed window. Add
            // the first rank of the next cycle to include the wraparound.
            let mut ranks = (0..BASIC_COLORS as u8)
                .filter(|&color| mask & (1 << color) != 0)
                .map(|color| self.rank(color));
            let first = ranks.next()?;
            let mut previous = first;
            let mut longest_gap = 0;
            for rank in ranks.chain(std::iter::once(first + variants)) {
                longest_gap = longest_gap.max(rank - previous - 1);
                previous = rank;
            }
            let entry_wait = longest_gap * period + minimum + 1;
            // Every exit needs a settled conversion, including the final one.
            waits[i] = entry_wait + period + 1;
        }
        self.budget(waits)
    }

    fn budget(&self, waits: [u32; MAX_EXCHANGES]) -> Option<Reservation> {
        // Each wait spans at most seven u16 periods plus two frames.
        let take_wait_frames = waits.iter().sum::<u32>();
        let move_frames = u32::from(self.moves).checked_mul(self.frames_per_move)?;
        let settle_frames =
            (u32::from(self.exchange_count) + 1).checked_mul(self.settle_frames_per_wait)?;
        let required_frames = move_frames
            .checked_add(take_wait_frames)?
            .checked_add(settle_frames)?
            .checked_add(self.input_and_capture_frames)?;
        Some(Reservation {
            waits,
            move_frames,
            take_wait_frames,
            settle_frames,
            required_frames,
            fits: u32::from(required_frames < self.remaining_frames),
        })
    }
}

#[no_mangle]
pub extern "C" fn ph_orb_fishing_timing_v1(request: FishingTiming) -> Reservation {
    std::panic::catch_unwind(|| request.reserve())
        .ok()
        .flatten()
        .unwrap_or_default()
}

#[no_mangle]
pub extern "C" fn ph_orb_hazard_fishing_timing_v1(
    request: FishingTiming,
    first_take_colors: u8,
    second_take_colors: u8,
) -> Reservation {
    std::panic::catch_unwind(|| request.reserve_hazards([first_take_colors, second_take_colors]))
        .ok()
        .flatten()
        .unwrap_or_default()
}
