// SPDX-License-Identifier: GPL-2.0-only
/* Draw on the bootloader splash before the display driver is up */
#include <linux/init.h>
#include <linux/io.h>
#include <linux/kami_bc.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <asm/early_ioremap.h>
#include <asm/cacheflush.h>
#include <asm/memory.h>

#define KAMI_FB_BASE	0x85200000UL
#define KAMI_FB_STRIDE	(1080 * 4)
#define KAMI_BAR_PITCH	48	/* rows from one bar to the next */
#define KAMI_BAR_ROWS	32	/* 32 rows = 135 KiB, fits one early_ioremap slot */

void __ref kami_bc(int bar)
{
	phys_addr_t phys = KAMI_FB_BASE + (phys_addr_t)bar * KAMI_BAR_PITCH * KAMI_FB_STRIDE;
	size_t size = KAMI_BAR_ROWS * KAMI_FB_STRIDE;
	void __iomem *p;
	size_t i;

	/* White progress bars only on request (kamibars); normal boots get the penguins. */
	if (!strstr(boot_command_line, "kamibars"))
		return;
	/* The splash region is reserved but stays in the linear map */
	if (slab_is_available()) {
		unsigned long va = (unsigned long)__va(phys);

		memset((void *)va, 0xff, size);
		dcache_clean_poc(va, va + size);
		return;
	}
	p = early_ioremap(phys, size);
	if (!p)
		return;
	for (i = 0; i < size; i += 4)
		writel_relaxed(0xffffffff, p + i);
	wmb();
	early_iounmap(p, size);
}

/*
 * Boot console drawn into the splash buffer. Registered right after
 * paging_init(), when the (reserved, mapped) splash region is reachable
 * through the linear map; replays the whole log, so an early hang or panic
 * message ends up on the panel. Bring-up only.
 */
#include <linux/console.h>
#include <linux/font.h>
#include <asm/cacheflush.h>
#include <asm/memory.h>
#include <asm/setup.h>
#include <linux/init.h>
#include <linux/string.h>
#include <linux/panic_notifier.h>
#include <linux/notifier.h>

#define KFB_W		1080
#define KFB_H		2400
#define KFB_SCALE	2
#define KFB_TOP		480	/* below the breadcrumb bars */
#define KFB_CW		(8 * KFB_SCALE)
#define KFB_CH		(16 * KFB_SCALE)
#define KFB_COLS	(KFB_W / KFB_CW)
#define KFB_ROWS	((KFB_H - KFB_TOP) / KFB_CH)

static u32 *kfb;
static int kfb_x, kfb_y;

static void kfb_flush_row(int row)
{
	unsigned long s = (unsigned long)(kfb + (KFB_TOP + row * KFB_CH) * KFB_W);

	dcache_clean_poc(s, s + KFB_CH * KFB_W * 4);
}

static void kfb_clear_row(int row)
{
	memset(kfb + (KFB_TOP + row * KFB_CH) * KFB_W, 0, KFB_CH * KFB_W * 4);
}

static void kfb_putc(char c)
{
	const u8 *glyph = (const u8 *)font_vga_8x16.data + (u8)c * 16;
	int gy, gx, sy, sx;

	for (gy = 0; gy < 16; gy++)
		for (gx = 0; gx < 8; gx++) {
			u32 px = (glyph[gy] & (0x80 >> gx)) ? 0xffffffff : 0xff000000;

			for (sy = 0; sy < KFB_SCALE; sy++)
				for (sx = 0; sx < KFB_SCALE; sx++)
					kfb[(KFB_TOP + kfb_y * KFB_CH + gy * KFB_SCALE + sy) * KFB_W +
					    kfb_x * KFB_CW + gx * KFB_SCALE + sx] = px;
		}
}

static void kfb_newline(void)
{
	kfb_flush_row(kfb_y);
	kfb_x = 0;
	kfb_y = (kfb_y + 1) % KFB_ROWS;
	kfb_clear_row(kfb_y);
}

static bool kfb_frozen;
static int kfb_mode;

static void kfb_write(struct console *con, const char *s, unsigned int n)
{
	if (kfb_frozen)
		return;
	/* kamifb=3: only display driver lines and errors stay on the panel. */
	if (kfb_mode == 3) {
		static const char * const keep[] = { "dsi", "sde", "drm", "panel",
			"rror", "fail", "Oops", "panic", "Call trace", " pc :", " lr :" };
		bool hit = false;
		size_t k;

		for (k = 0; k < ARRAY_SIZE(keep) && !hit; k++)
			hit = strnstr(s, keep[k], n) != NULL;
		if (!hit || strnstr(s, "Modules linked in", n))
			return;
	}
	/* Keep the first oops and everything logged before it on the panel. */
	if (kfb_mode == 3 && strnstr(s, "Internal error:", n))
		kfb_frozen = true;
	while (n--) {
		char c = *s++;

		if (c == '\n') {
			kfb_newline();
			continue;
		}
		if (kfb_x >= KFB_COLS)
			kfb_newline();
		kfb_putc(c);
		kfb_x++;
	}
	kfb_flush_row(kfb_y);
}

static struct console kfb_console = {
	.name	= "kamifb",
	.write	= kfb_write,
	.flags	= CON_PRINTBUFFER | CON_ENABLED | CON_BOOT | CON_ANYTIME,
	.index	= -1,
};

/*
 * kamifb=1: draw the log until late_initcall (before any module, so before
 * msm_drm can take over and free the splash buffer). kamifb=2: keep it
 * (only for boots without the display driver).
 */

void __init kami_fbcon_early(void)
{
	const char *opt = strstr(boot_command_line, "kamifb=");

	if (!opt)
		return;
	kfb_mode = opt[7] - '0';
	if (kfb_mode < 1)
		return;
	kfb = (u32 *)__va(KAMI_FB_BASE);
	kfb_clear_row(0);
	register_console(&kfb_console);
}

/*
 * Freeze the panel text when a panic starts: the oops and the panic line
 * are already drawn, and the panic notifiers (UFS register dumps etc.)
 * would otherwise scroll them away before the reboot.
 */
static int kfb_panic(struct notifier_block *nb, unsigned long ev, void *p)
{
	kfb_frozen = true;
	return NOTIFY_DONE;
}

static struct notifier_block kfb_panic_nb = {
	.notifier_call	= kfb_panic,
	.priority	= INT_MAX,
};

static int __init kami_fbcon_panic_init(void)
{
	if (kfb_mode)
		atomic_notifier_chain_register(&panic_notifier_list, &kfb_panic_nb);
	return 0;
}
early_initcall(kami_fbcon_panic_init);

/*
 * Classic boot penguins: one Tux per CPU across the top of the splash plus the
 * kernel banner, like fbcon draws on a desktop. Drawn into the bootloader
 * splash buffer, which stays on the panel until Android's first frame.
 */
#include <linux/cpumask.h>
#include <linux/linux_logo.h>
#include <linux/printk.h>

#define KPEN_TOP	96	/* below the status bar / punch hole */
#define KPEN_GAP	8

static void __init kpen_text(u32 *fb, int x, int y, const char *s)
{
	const int scale = 2;

	for (; *s && x + 8 * scale <= KFB_W; s++, x += 8 * scale) {
		const u8 *glyph = (const u8 *)font_vga_8x16.data + (u8)*s * 16;
		int gy, gx, sy, sx;

		for (gy = 0; gy < 16; gy++)
			for (gx = 0; gx < 8; gx++) {
				u32 px = (glyph[gy] & (0x80 >> gx)) ? 0xffffffff : 0xff000000;

				for (sy = 0; sy < scale; sy++)
					for (sx = 0; sx < scale; sx++)
						fb[(y + gy * scale + sy) * KFB_W + x + gx * scale + sx] = px;
			}
	}
}

static int __init kami_penguins(void)
{
	const struct linux_logo *logo = &logo_linux_clut224;
	u32 *fb = (u32 *)__va(KAMI_FB_BASE);
	unsigned int n = num_possible_cpus(), i;
	int w = logo->width, h = logo->height, x, y, rows, row_h;
	char line[128];
	unsigned long s, e;

	if (kfb_mode || strstr(boot_command_line, "kamibars") || strstr(boot_command_line, "nopenguins"))
		return 0;
	/* Wrap to further rows if the CPUs do not fit across the panel. */
	rows = DIV_ROUND_UP(n * (w + KPEN_GAP), KFB_W);
	row_h = h + KPEN_GAP;
	/* also wipe bar 1 (painted from head.S with the MMU off, rows 48..80) */
	memset(fb + 48 * KFB_W, 0, (KPEN_TOP - 48) * KFB_W * 4);
	memset(fb + KPEN_TOP * KFB_W, 0, (rows * row_h + 64) * KFB_W * 4);
	for (i = 0; i < n; i++) {
		int ox = (i % (KFB_W / (w + KPEN_GAP))) * (w + KPEN_GAP) + KPEN_GAP;
		int oy = KPEN_TOP + (i / (KFB_W / (w + KPEN_GAP))) * row_h;

		for (y = 0; y < h; y++)
			for (x = 0; x < w; x++) {
				const u8 *c = logo->clut + 3 * (logo->data[y * w + x] - 32);

				fb[(oy + y) * KFB_W + ox + x] = 0xff000000 | c[0] << 16 | c[1] << 8 | c[2];
			}
	}
	y = KPEN_TOP + rows * row_h + 8;
	/* "Linux version <release> (<user>@<host>)" from the banner, cut before the toolchain part */
	strscpy(line, linux_banner, sizeof(line));
	{
		char *p = strchr(line, '(');

		p = p ? strchr(p + 1, '(') : NULL;
		if (p && p > line)
			p[-1] = '\0';
	}
	kpen_text(fb, KPEN_GAP, y, line);
	s = (unsigned long)(fb + 48 * KFB_W);
	e = (unsigned long)(fb + (y + 32) * KFB_W);
	dcache_clean_poc(s, e);
	return 0;
}
early_initcall(kami_penguins);

static int __init kami_fbcon_late(void)
{
	if (kfb_mode == 1)
		unregister_console(&kfb_console);
	return 0;
}
late_initcall(kami_fbcon_late);
