// SPDX-License-Identifier: Apache-2.0
#![no_std]
#![allow(dead_code)]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {
        core::hint::spin_loop()
    }
}

mod capture_format;
use capture_format::{Dictionary, Rect, Sink, Storage, VideoFormat, FRAME_BYTES, PIXELS};
use core::{mem::MaybeUninit, ptr};
// SPDX-License-Identifier: Apache-2.0
// Original Chaos authors. Reused by permission from WenHuaYiYang/Chaos-Module
// at b2dcd6b9315552d5becce52a2181cc322f8f9a51, supervisor/src/capture_settings.rs (settings and parser only).
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Settings {
    pub format: VideoFormat,
    pub recording: Storage,
    pub screenshot: Storage,
    pub screenshot_png: bool,
}
impl Settings {
    pub const DEFAULT: Self = Self {
        format: VideoFormat::Gif,
        recording: Storage::OfflineLog,
        screenshot: Storage::OfflineLog,
        screenshot_png: true,
    };
    pub fn pack(self) -> u32 {
        self.format as u32
            | ((self.recording as u32) << 1)
            | ((self.screenshot as u32) << 2)
            | ((self.screenshot_png as u32) << 3)
    }
    pub fn unpack(bits: u32) -> Self {
        Self {
            format: if bits & 1 == 0 {
                VideoFormat::Gif
            } else {
                VideoFormat::Apng
            },
            recording: if bits & 2 == 0 {
                Storage::OfflineLog
            } else {
                Storage::Media
            },
            screenshot: if bits & 4 == 0 {
                Storage::OfflineLog
            } else {
                Storage::Media
            },
            screenshot_png: bits & 8 != 0,
        }
    }
    fn bytes(self) -> [u8; 8] {
        let shot = self.screenshot as u8 | ((self.screenshot_png as u8) << 1);
        [
            b'C',
            b'A',
            b'P',
            b'3',
            self.format as u8,
            self.recording as u8,
            shot,
            self.format as u8 ^ self.recording as u8 ^ shot ^ 0x5a,
        ]
    }
}
fn parse(bytes: &[u8; 8]) -> Option<Settings> {
    // CAP2 has no PNG preference, so migrate it to the enabled default.
    // CAP3 preserves the explicitly saved switch in bit 1 of the screenshot byte.
    let old = &bytes[..4] == b"CAP2";
    if (!old && &bytes[..4] != b"CAP3")
        || bytes[4] > 1
        || bytes[5] > 1
        || bytes[6] > if old { 1 } else { 3 }
        || bytes[7] != bytes[4] ^ bytes[5] ^ bytes[6] ^ 0x5a
    {
        return None;
    }
    Some(Settings::unpack(
        bytes[4] as u32
            | (bytes[5] as u32) << 1
            | ((bytes[6] & 1) as u32) << 2
            | ((bytes[6] >> 1) as u32) << 3
            | if old { 8 } else { 0 },
    ))
}

#[no_mangle]
pub unsafe extern "C" fn capture_parse(raw: *const [u8; 8], out: *mut [u8; 4]) -> i32 {
    let Some(cfg) = parse(&*raw) else {
        return -22;
    };
    out.write([
        cfg.screenshot as u8,
        cfg.screenshot_png as u8,
        (cfg.format == VideoFormat::Gif) as u8,
        cfg.recording as u8,
    ]);
    0
}
#[no_mangle]
pub unsafe extern "C" fn old_media(name: *const u8, n: u32) -> i32 {
    if n > 39 {
        return 0;
    }
    match capture_format::kind(core::slice::from_raw_parts(name, n as usize)) {
        Some(capture_format::Kind::Screenshot) => 1,
        Some(_) => 2,
        None => 0,
    }
}
type Write = unsafe extern "C" fn(*const u8, u32, u32) -> i32;
struct Writer(Write, u32);
impl Sink for Writer {
    fn put(&mut self, bytes: &[u8]) -> Result<(), i32> {
        if bytes.is_empty() {
            return Ok(());
        }
        let rc = unsafe { (self.0)(bytes.as_ptr(), bytes.len() as u32, u32::MAX) };
        if rc != 0 {
            return Err(rc);
        }
        self.1 += bytes.len() as u32;
        Ok(())
    }
}
// Only the recorder worker owns this state. Keep the LZW table off its stack.
static mut DICT: MaybeUninit<Dictionary> = MaybeUninit::zeroed();
static mut PREVIOUS: [u8; PIXELS] = [0; PIXELS];
static mut OFFSET: u32 = 0;
static mut DELAY_POS: u32 = 0;
static mut HOLD_MS: u32 = 0;
unsafe fn update_delay(sink: Write) -> Result<(), i32> {
    let delay = ((HOLD_MS + 5) / 10).clamp(1, 65535) as u16;
    if sink(delay.to_le_bytes().as_ptr(), 2, DELAY_POS) == 0 {
        Ok(())
    } else {
        Err(-5)
    }
}
unsafe fn record(op: u32, pixels: *const u8, ms: u32, sink: Write) -> Result<(), i32> {
    let mut writer = Writer(sink, OFFSET);
    match op {
        3 => {
            writer.1 = 0;
            DELAY_POS = 0;
            HOLD_MS = 0;
            capture_format::gif_header(&mut writer)?;
        }
        4 if !pixels.is_null() => {
            let bgr = core::slice::from_raw_parts(pixels, FRAME_BYTES);
            let indexed = &mut *ptr::addr_of_mut!(PREVIOUS);
            let rect = if DELAY_POS == 0 {
                Rect::FULL
            } else {
                HOLD_MS = HOLD_MS.saturating_add(ms);
                let Some(rect) = capture_format::changed_rect(bgr, indexed) else {
                    return Ok(());
                };
                update_delay(sink)?;
                rect
            };
            capture_format::quantize(bgr, indexed);
            DELAY_POS = writer.1 + 4;
            HOLD_MS = 0;
            capture_format::gif_frame(
                &mut writer,
                indexed,
                rect,
                7,
                (&mut *ptr::addr_of_mut!(DICT)).assume_init_mut(),
            )?;
        }
        5 if DELAY_POS != 0 => {
            HOLD_MS = HOLD_MS.saturating_add(67);
            update_delay(sink)?;
            writer.put(&[0x3b])?;
            DELAY_POS = 0;
        }
        _ => return Err(-22),
    }
    OFFSET = writer.1;
    Ok(())
}
#[no_mangle]
pub unsafe extern "C" fn capture_gif(op: u32, pixels: *const u8, ms: u32, sink: Write) -> i32 {
    record(op, pixels, ms, sink).err().unwrap_or(0)
}
