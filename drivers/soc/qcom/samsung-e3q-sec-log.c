// SPDX-License-Identifier: GPL-2.0-only
/*
 * Persistent early console for Samsung Galaxy S24 Ultra bring-up.
 *
 * Samsung ABL and the downstream kernel share a 2 MiB sec_log_buf ring.
 * Preserve its exact 16-byte on-memory header so a later Android or recovery
 * boot can expose the mainline printk stream through /proc/last_kmsg.
 */

#include <linux/console.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_reserved_mem.h>
#include <linux/platform_device.h>

#define SEC_LOG_MAGIC	0x4d474f4c /* "LOGM" on little-endian ARM64 */

struct sec_log_header {
	u32 boot_count;
	u32 magic;
	u32 index;
	u32 previous_index;
	u8 data[];
};

struct e3q_sec_log {
	struct sec_log_header *header;
	size_t data_size;
	struct console console;
};

static void notrace e3q_sec_log_write(struct console *console,
				      const char *text, unsigned int count)
{
	struct e3q_sec_log *log = container_of(console, struct e3q_sec_log,
					       console);
	size_t first;
	u32 index;

	if (!log || !count || !log->data_size)
		return;

	if (count > log->data_size) {
		text += count - log->data_size;
		count = log->data_size;
	}

	index = READ_ONCE(log->header->index);
	first = min_t(size_t, count, log->data_size -
		      index % log->data_size);
	memcpy(&log->header->data[index % log->data_size], text, first);
	if (first != count)
		memcpy(log->header->data, text + first, count - first);

	/*
	 * The downstream index is monotonic.  Keep previous_index current too:
	 * Samsung firmware normally snapshots it during a managed reset, while a
	 * forced-key warm reset from a failed mainline boot can bypass that path.
	 */
	index += count;
	WRITE_ONCE(log->header->index, index);
	WRITE_ONCE(log->header->previous_index, index);
}

static int e3q_sec_log_probe(struct platform_device *pdev)
{
	struct device_node *memory_node;
	struct reserved_mem *reserved;
	struct e3q_sec_log *log;
	void *memory;

	memory_node = of_parse_phandle(pdev->dev.of_node, "memory-region", 0);
	if (!memory_node)
		return dev_err_probe(&pdev->dev, -EINVAL,
				     "missing memory-region\n");

	reserved = of_reserved_mem_lookup(memory_node);
	of_node_put(memory_node);
	if (!reserved || reserved->size <= sizeof(struct sec_log_header))
		return dev_err_probe(&pdev->dev, -EINVAL,
				     "invalid sec_log_buf reservation\n");

	log = devm_kzalloc(&pdev->dev, sizeof(*log), GFP_KERNEL);
	if (!log)
		return -ENOMEM;

	memory = devm_memremap(&pdev->dev, reserved->base, reserved->size,
			       MEMREMAP_WB);
	if (IS_ERR(memory))
		return dev_err_probe(&pdev->dev, PTR_ERR(memory),
				     "cannot map sec_log_buf\n");

	log->header = memory;
	log->data_size = reserved->size - sizeof(*log->header);

	if (READ_ONCE(log->header->magic) != SEC_LOG_MAGIC) {
		WRITE_ONCE(log->header->boot_count, 0);
		WRITE_ONCE(log->header->magic, SEC_LOG_MAGIC);
	}
	WRITE_ONCE(log->header->boot_count,
		   READ_ONCE(log->header->boot_count) + 1);
	WRITE_ONCE(log->header->previous_index,
		   READ_ONCE(log->header->index));
	WRITE_ONCE(log->header->index, 0);

	strscpy(log->console.name, "sec_log", sizeof(log->console.name));
	log->console.write = e3q_sec_log_write;
	log->console.flags = CON_ENABLED | CON_ANYTIME | CON_PRINTBUFFER;
	log->console.index = -1;

	register_console(&log->console);
	platform_set_drvdata(pdev, log);

	dev_info(&pdev->dev, "persistent console at %pa (%zu bytes)\n",
		 &reserved->base, (size_t)reserved->size);

	return 0;
}

static void e3q_sec_log_remove(struct platform_device *pdev)
{
	struct e3q_sec_log *log = platform_get_drvdata(pdev);

	unregister_console(&log->console);
}

static const struct of_device_id e3q_sec_log_of_match[] = {
	{ .compatible = "samsung,e3q-sec-kernel-log" },
	{ .compatible = "samsung,kernel_log_buf" },
	{ }
};
MODULE_DEVICE_TABLE(of, e3q_sec_log_of_match);

static struct platform_driver e3q_sec_log_driver = {
	.probe = e3q_sec_log_probe,
	.remove = e3q_sec_log_remove,
	.driver = {
		.name = "e3q-sec-kernel-log",
		.of_match_table = e3q_sec_log_of_match,
	},
};
builtin_platform_driver(e3q_sec_log_driver);
