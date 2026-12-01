/*
 * Copyright (c) 2024 BayLibre SAS
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/crc.h>
#include <zephyr/ztest.h>

#if defined(CONFIG_BOARD_NATIVE_SIM)
#include <zephyr/kernel.h>
#endif

#include <bm/fs/bm_zms.h>
#include <bm_zms_priv.h>

/* Arbitrary block size. */
#define TEST_SECTOR_SIZE 1024U
#define TEST_SECTOR_COUNT 4U
#define TEST_PARTITION_SIZE (TEST_SECTOR_SIZE * TEST_SECTOR_COUNT)
#define TEST_DATA_ID 1

#if defined(CONFIG_BOARD_NATIVE_SIM)
static uint8_t mem[TEST_PARTITION_SIZE];
#define TEST_PARTITION_START ((off_t)mem)
K_SEM_DEFINE(mount_sem, 0, 1);
K_SEM_DEFINE(clear_sem, 0, 1);
K_SEM_DEFINE(write_sem, 0, 1);
#else
#define TEST_PARTITION_START PARTITION_ADDRESS(storage_partition)
#endif

#if defined(CONFIG_SOFTDEVICE)
static volatile bool write_notif;
#endif

struct bm_zms_fixture {
	struct bm_zms_fs fs;
	struct bm_zms_fs_config config;
};

static bool nvm_is_full;
static bool fs_is_init;
static int mount_result;

/* Storage API that fails every write after writes_left reaches 0,
 * without changing the storage, like a power cut.
 * A negative writes_left means no limit.
 */
static const struct bm_storage_api *real_api;
static struct bm_storage_api power_cut_api;
static int writes_left = -1;

static void wait_for_write(void)
{
#if defined(CONFIG_BOARD_NATIVE_SIM)
	k_sem_take(&write_sem, K_FOREVER);
#elif defined(CONFIG_SOFTDEVICE)
	while (!write_notif) {
		k_cpu_idle();
	}
	write_notif = false;
#endif
}

static void wait_for_mount(void)
{
#if defined(CONFIG_BOARD_NATIVE_SIM)
	k_sem_take(&mount_sem, K_FOREVER);
#elif defined(CONFIG_SOFTDEVICE)
	while (!fs_is_init) {
		k_cpu_idle();
	}
#endif
	zassert_true(mount_result == 0, "bm_zms_mount call failed, res %d", mount_result);
}

static void wait_for_clear(void)
{
#if defined(CONFIG_BOARD_NATIVE_SIM)
	k_sem_take(&clear_sem, K_FOREVER);
#elif defined(CONFIG_SOFTDEVICE)
	while (fs_is_init) {
		k_cpu_idle();
	}
#endif
}

void bm_zms_test_evt_handler(const struct bm_zms_evt *evt)
{
	switch (evt->evt_type) {
	case BM_ZMS_EVT_MOUNT:
		mount_result = evt->result;
		fs_is_init = true;
#if defined(CONFIG_BOARD_NATIVE_SIM)
		k_sem_give(&mount_sem);
#endif
		break;
	case BM_ZMS_EVT_CLEAR:
		fs_is_init = false;
#if defined(CONFIG_BOARD_NATIVE_SIM)
		k_sem_give(&clear_sem);
#endif
		zassert_true(evt->result == 0, "bm_zms_clear call failed, res %d",
			     evt->result);
		break;
	case BM_ZMS_EVT_WRITE:
	case BM_ZMS_EVT_DELETE:
#if defined(CONFIG_BOARD_NATIVE_SIM)
		k_sem_give(&write_sem);
#elif defined(CONFIG_SOFTDEVICE)
		write_notif = true;
#endif
		if (evt->result == -ENOSPC) {
			nvm_is_full = true;
			return;
		} else if (evt->result) {
			printf("BM_ZMS Error received %d\n", evt->result);
		}

		break;
	default:
		printf("BM_ZMS unexpected event received %d\n", evt->evt_type);
		break;
	}
}

static void *setup(void)
{
	static struct bm_zms_fixture fixture;

	memset(&fixture, 0, sizeof(struct bm_zms_fixture));
	fixture.config.offset = TEST_PARTITION_START;
	fixture.config.sector_size = TEST_SECTOR_SIZE;
	fixture.config.sector_count = TEST_SECTOR_COUNT;
	fixture.config.evt_handler = bm_zms_test_evt_handler;

#if defined(CONFIG_BM_STORAGE_BACKEND_SD)
	fixture.config.storage_api = &bm_storage_sd_api;
#elif defined(CONFIG_BM_STORAGE_BACKEND_NATIVE_SIM)
	fixture.config.storage_api = &bm_storage_native_sim_api;
#endif

	return &fixture;
}

static void before(void *data)
{
	nvm_is_full = false;
}

static void after(void *data)
{
	struct bm_zms_fixture *fixture = (struct bm_zms_fixture *)data;

	if (fixture->config.storage_api == &power_cut_api) {
		writes_left = -1;
		fixture->config.storage_api = real_api;
		/* Clear also after a failed mount, so the next tests start from empty storage. */
		fixture->fs.init_flags.initialized = true;
		fs_is_init = true;
	}

	/* Clear BM_ZMS */
	if (fs_is_init) {
		int err;

		err = bm_zms_clear(&fixture->fs);
		zassert_true(err == 0, "zms_clear call failed, err %d", err);
		wait_for_clear();
	}

	fixture->config.sector_count = TEST_SECTOR_COUNT;
}

ZTEST_SUITE(bm_zms, NULL, setup, before, after, NULL);

ZTEST_F(bm_zms, test_bm_zms_mount)
{
	int err;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");
}

static void execute_long_pattern_write(uint32_t id, struct bm_zms_fs *fs)
{
	char rd_buf[512];
	char wr_buf[512];
	char pattern[] = {0xDE, 0xAD, 0xBE, 0xEF};
	size_t len;

	len = bm_zms_read(fs, id, rd_buf, sizeof(rd_buf));
	zassert_true(len == -ENOENT, "bm_zms_read unexpected failure");

	BUILD_ASSERT((sizeof(wr_buf) % sizeof(pattern)) == 0);
	for (int i = 0; i < sizeof(wr_buf); i += sizeof(pattern)) {
		memcpy(wr_buf + i, pattern, sizeof(pattern));
	}

	len = bm_zms_write(fs, id, wr_buf, sizeof(wr_buf));
	zassert_true(len == sizeof(wr_buf), "bm_zms_write failed");

	wait_for_write();

	len = bm_zms_read(fs, id, rd_buf, sizeof(rd_buf));
	zassert_true(len == sizeof(rd_buf), "bm_zms_read unexpected failure");
	zassert_mem_equal(wr_buf, rd_buf, sizeof(rd_buf),
			  "RD buff should be equal to the WR buff");
}

ZTEST_F(bm_zms, test_bm_zms_write)
{
	int err;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	zassert_true(err == 0, "zms_mount call failed, err %d", err);
	wait_for_mount();

	execute_long_pattern_write(TEST_DATA_ID, &fixture->fs);
}

ZTEST_F(bm_zms, test_zms_gc)
{
	int err;
	int len;
	uint8_t buf[32];
	uint8_t rd_buf[32];
	const uint8_t max_id = 10;
	/* 21st write will trigger GC. */
	const uint16_t max_writes = 21;

	fixture->config.sector_count = 2;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "zms_mount call failed, err %d", err);

	for (int i = 0; i < max_writes; i++) {
		uint8_t id = (i % max_id);
		uint8_t id_data = id + max_id * (i / max_id);

		memset(buf, id_data, sizeof(buf));

		len = bm_zms_write(&fixture->fs, id, buf, sizeof(buf));
		wait_for_write();
		zassert_true(len == sizeof(buf), "bm_zms_write failed");
	}

	for (int id = 0; id < max_id; id++) {
		len = bm_zms_read(&fixture->fs, id, rd_buf, sizeof(buf));
		zassert_true(len == sizeof(rd_buf), "bm_zms_read unexpected failure");

		for (int i = 0; i < sizeof(rd_buf); i++) {
			rd_buf[i] = rd_buf[i] % max_id;
			buf[i] = id;
		}
		zassert_mem_equal(buf, rd_buf, sizeof(rd_buf),
				  "RD buff should be equal to the WR buff");
	}

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	for (int id = 0; id < max_id; id++) {
		len = bm_zms_read(&fixture->fs, id, rd_buf, sizeof(buf));
		zassert_true(len == sizeof(rd_buf), "bm_zms_read unexpected failure %d", len);

		for (int i = 0; i < sizeof(rd_buf); i++) {
			rd_buf[i] = rd_buf[i] % max_id;
			buf[i] = id;
		}
		zassert_mem_equal(buf, rd_buf, sizeof(rd_buf),
				  "RD buff should be equal to the WR buff");
	}
}

static void write_content(uint32_t max_id, uint32_t begin, uint32_t end, struct bm_zms_fs *fs)
{
	uint8_t buf[32];
	ssize_t len;

	for (int i = begin; i < end; i++) {
		uint8_t id = (i % max_id);
		uint8_t id_data = id + max_id * (i / max_id);

		memset(buf, id_data, sizeof(buf));

		len = bm_zms_write(fs, id, buf, sizeof(buf));
		wait_for_write();
		zassert_true(len == sizeof(buf), "bm_zms_write failed");
	}
}

static void check_content(uint32_t max_id, struct bm_zms_fs *fs)
{
	uint8_t rd_buf[32];
	uint8_t buf[32];
	ssize_t len;

	for (int id = 0; id < max_id; id++) {
		len = bm_zms_read(fs, id, rd_buf, sizeof(buf));
		zassert_true(len == sizeof(rd_buf), "bm_zms_read unexpected failure");

		for (int i = 0; i < ARRAY_SIZE(rd_buf); i++) {
			rd_buf[i] = rd_buf[i] % max_id;
			buf[i] = id;
		}
		zassert_mem_equal(buf, rd_buf, sizeof(rd_buf),
				  "RD buff should be equal to the WR buff");
	}
}

/**
 * Full round of GC over 3 sectors
 */
ZTEST_F(bm_zms, test_zms_gc_3sectors)
{
	int err;
	const uint16_t max_id = 10;
	/* 41st write will trigger 1st GC. */
	const uint16_t max_writes = 41;
	/* 61st write will trigger 2nd GC. */
	const uint16_t max_writes_2 = 41 + 20;
	/* 81st write will trigger 3rd GC. */
	const uint16_t max_writes_3 = 41 + 20 + 20;
	/* 101st write will trigger 4th GC. */
	const uint16_t max_writes_4 = 41 + 20 + 20 + 20;

	fixture->config.sector_count = 3;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure err %d", err);
	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 0, "unexpected write sector");

	/* Trigger 1st GC */
	write_content(max_id, 0, max_writes, &fixture->fs);

	/* sector sequence: empty,closed, write */
	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 2, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 2, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	/* Trigger 2nd GC */
	write_content(max_id, max_writes, max_writes_2, &fixture->fs);

	/* sector sequence: write, empty, closed */
	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 0, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	zassert_true(err == 0, "bm_zms_mount call failure");
	wait_for_mount();

	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 0, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	/* Trigger 3rd GC */
	write_content(max_id, max_writes_2, max_writes_3, &fixture->fs);

	/* sector sequence: closed, write, empty */
	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 1, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 1, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	/* Trigger 4th GC */
	write_content(max_id, max_writes_3, max_writes_4, &fixture->fs);

	/* sector sequence: empty,closed, write */
	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 2, "unexpected write sector");
	check_content(max_id, &fixture->fs);

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	zassert_equal(fixture->fs.ate_wra >> ADDR_SECT_SHIFT, 2, "unexpected write sector");
	check_content(max_id, &fixture->fs);
}

/**
 * @brief Test case when storage becomes full, so only deletion is possible.
 */
ZTEST_F(bm_zms, test_zms_full_sector)
{
	int err;
	ssize_t len;
	uint32_t filling_id = 0;
	uint32_t data_read;

	fixture->config.sector_count = 3;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	while (!nvm_is_full) {
		len = bm_zms_write(&fixture->fs, filling_id, &filling_id, sizeof(filling_id));
		wait_for_write();
		if (len == -ENOSPC) {
			break;
		}
		zassert_true(len == sizeof(filling_id), "bm_zms_write failed");
		filling_id++;
	}
	return;

	/* check whether can delete whatever from full storage */
	err = bm_zms_delete(&fixture->fs, 1);
	wait_for_write();
	zassert_true(err == 0, "bm_zms_delete call failure");

	/* the last sector is full now, test re-initialization */
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	len = bm_zms_write(&fixture->fs, filling_id, &filling_id, sizeof(filling_id));
	wait_for_write();
	zassert_true(len == sizeof(filling_id), "bm_zms_write failed");

	/* sanitycheck on ZMS content */
	for (int i = 0; i <= filling_id; i++) {
		len = bm_zms_read(&fixture->fs, i, &data_read, sizeof(data_read));
		if (i == 1) {
			zassert_true(len == -ENOENT,
						 "bm_zms_read shouldn't found the entry");
		} else {
			zassert_true(len == sizeof(data_read), "bm_zms_read failed");
			zassert_equal(data_read, i, "read unexpected data");
		}
	}
}

ZTEST_F(bm_zms, test_delete)
{
	int err;
	ssize_t len;
	uint32_t filling_id;
	uint32_t data_read;
	uint32_t ate_wra;
	uint32_t data_wra;

	fixture->config.sector_count = 3;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	for (filling_id = 0; filling_id < 10; filling_id++) {
		len = bm_zms_write(&fixture->fs, filling_id, &filling_id, sizeof(filling_id));
		wait_for_write();

		zassert_true(len == sizeof(filling_id), "bm_zms_write failed");

		if (filling_id != 0) {
			continue;
		}

		/* delete the first entry while it is the most recent one */
		err = bm_zms_delete(&fixture->fs, filling_id);
		wait_for_write();
		zassert_true(err == 0, "bm_zms_delete call failure");

		len = bm_zms_read(&fixture->fs, filling_id, &data_read, sizeof(data_read));
		zassert_true(len == -ENOENT, "bm_zms_read shouldn't found the entry");
	}

	/* delete existing entry */
	err = bm_zms_delete(&fixture->fs, 1);
	wait_for_write();
	zassert_true(err == 0, "bm_zms_delete call failure");

	len = bm_zms_read(&fixture->fs, 1, &data_read, sizeof(data_read));
	zassert_true(len == -ENOENT, "bm_zms_read shouldn't found the entry");

	ate_wra = fixture->fs.ate_wra;
	data_wra = fixture->fs.data_wra;
}

#if defined(CONFIG_BM_ZMS_LOOKUP_CACHE)
static size_t num_matching_cache_entries(uint64_t addr, bool compare_sector_only,
					 struct bm_zms_fs *fs)
{
	size_t num = 0;
	uint64_t mask = compare_sector_only ? ADDR_SECT_MASK : UINT64_MAX;

	for (int i = 0; i < CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE; i++) {
		if ((fs->lookup_cache[i] & mask) == addr) {
			num++;
		}
	}

	return num;
}

static size_t num_occupied_cache_entries(struct bm_zms_fs *fs)
{
	return CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE -
	       num_matching_cache_entries(ZMS_LOOKUP_CACHE_NO_ADDR, false, fs);
}
#endif

/*
 * Test that ZMS lookup cache is properly rebuilt on bm_zms_mount(), or initialized
 * to ZMS_LOOKUP_CACHE_NO_ADDR if the store is empty.
 */
ZTEST_F(bm_zms, test_zms_cache_init)
{
#if defined(CONFIG_BM_ZMS_LOOKUP_CACHE)
	int err;
	size_t num;
	uint64_t ate_addr;
	uint8_t data = 0;

	/* Test cache initialization when the store is empty */

	fixture->config.sector_count = 3;
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	num = num_occupied_cache_entries(&fixture->fs);
	zassert_equal(num, 0, "uninitialized cache");

	/* Test cache update after bm_zms_write() */

	ate_addr = fixture->fs.ate_wra;
	err = bm_zms_write(&fixture->fs, 1, &data, sizeof(data));
	zassert_equal(err, sizeof(data), "bm_zms_write call failure");
	wait_for_write();

	num = num_occupied_cache_entries(&fixture->fs);
	zassert_equal(num, 1, "cache not updated after write");

	num = num_matching_cache_entries(ate_addr, false, &fixture->fs);
	zassert_equal(num, 1, "invalid cache entry after write");

	/* Test cache initialization when the store is non-empty */

	memset(fixture->fs.lookup_cache, 0xAA, sizeof(fixture->fs.lookup_cache));
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	num = num_occupied_cache_entries(&fixture->fs);
	zassert_equal(num, 1, "uninitialized cache after restart");

	num = num_matching_cache_entries(ate_addr, false, &fixture->fs);
	zassert_equal(num, 1, "invalid cache entry after restart");
#endif
}

/*
 * Test that even after writing more ZMS IDs than the number of ZMS lookup cache
 * entries they all can be read correctly.
 */
ZTEST_F(bm_zms, test_zms_cache_collission)
{
#if defined(CONFIG_BM_ZMS_LOOKUP_CACHE)
	int err;
	uint16_t data;

	fixture->config.sector_count = 4;
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	for (int id = 0; id < CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE + 1; id++) {
		data = id;
		err = bm_zms_write(&fixture->fs, id, &data, sizeof(data));
		zassert_equal(err, sizeof(data), "bm_zms_write call failure");
		wait_for_write();
	}

	for (int id = 0; id < CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE + 1; id++) {
		err = bm_zms_read(&fixture->fs, id, &data, sizeof(data));
		zassert_equal(err, sizeof(data), "bm_zms_read call failure");
		zassert_equal(data, id, "incorrect data read");
	}
#endif
}

/*
 * Test that ZMS lookup cache does not contain any address from gc-ed sector
 */
ZTEST_F(bm_zms, test_zms_cache_gc)
{
#if defined(CONFIG_BM_ZMS_LOOKUP_CACHE)
	int err;
	size_t num;
	uint16_t data = 0;

	fixture->config.sector_count = 3;
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	/* Fill the first sector with writes of ID 1 */

	while (fixture->fs.data_wra + sizeof(data) + sizeof(struct zms_ate) <=
	       fixture->fs.ate_wra) {
		++data;
		err = bm_zms_write(&fixture->fs, 1, &data, sizeof(data));
		zassert_equal(err, sizeof(data), "bm_zms_write call failure");
		wait_for_write();
	}

	/* Verify that cache contains a single entry for sector 0 */

	num = num_matching_cache_entries(0ULL << ADDR_SECT_SHIFT, true, &fixture->fs);
	zassert_equal(num, 1, "invalid cache content after filling sector 0");

	/* Fill the second sector with writes of ID 2 */

	while ((fixture->fs.ate_wra >> ADDR_SECT_SHIFT) != 2) {
		++data;
		err = bm_zms_write(&fixture->fs, 2, &data, sizeof(data));
		zassert_equal(err, sizeof(data), "bm_zms_write call failure");
		wait_for_write();
	}

	/*
	 * At this point sector 0 should have been gc-ed. Verify that action is
	 * reflected by the cache content.
	 */

	num = num_matching_cache_entries(0ULL << ADDR_SECT_SHIFT, true, &fixture->fs);
	zassert_equal(num, 0, "not invalidated cache entries aftetr gc");

	num = num_matching_cache_entries(2ULL << ADDR_SECT_SHIFT, true, &fixture->fs);
	zassert_equal(num, 2, "invalid cache content after gc");
#endif
}

/*
 * Test ZMS lookup cache hash quality.
 */
ZTEST_F(bm_zms, test_zms_cache_hash_quality)
{
#if defined(CONFIG_BM_ZMS_LOOKUP_CACHE)
	const size_t MIN_CACHE_OCCUPANCY = CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE * 6 / 10;
	int err;
	size_t num;
	uint32_t id;
	uint16_t data;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	/* Write ZMS IDs from 0 to CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE - 1 */

	for (int i = 0; i < CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE; i++) {
		id = i;
		data = 0;

		err = bm_zms_write(&fixture->fs, id, &data, sizeof(data));
		zassert_equal(err, sizeof(data), "bm_zms_write call failure");
		wait_for_write();
	}

	/* Verify that at least 60% cache entries are occupied */

	num = num_occupied_cache_entries(&fixture->fs);
	TC_PRINT("Cache occupancy: %u\n", (unsigned int)num);
	zassert_between_inclusive(num, MIN_CACHE_OCCUPANCY, CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE,
				  "too low cache occupancy - poor hash quality");

	err = bm_zms_clear(&fixture->fs);
	zassert_true(err == 0, "bm_zms_clear call failure");

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	/* Write CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE ZMS IDs that form the following
	 * series: 0, 4, 8...
	 */

	for (int i = 0; i < CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE; i++) {
		id = i * 4;
		data = 0;

		err = bm_zms_write(&fixture->fs, id, &data, sizeof(data));
		zassert_equal(err, sizeof(data), "bm_zms_write call failure");
		wait_for_write();
	}

	/* Verify that at least 60% cache entries are occupied */

	num = num_occupied_cache_entries(&fixture->fs);
	TC_PRINT("Cache occupancy: %u\n", (unsigned int)num);
	zassert_between_inclusive(num, MIN_CACHE_OCCUPANCY, CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE,
				  "too low cache occupancy - poor hash quality");

#endif
}

/*
 * Test ZMS write with number of bytes that is not mulitple of the program unit
 */
ZTEST_F(bm_zms, test_bm_zms_write_prime)
{
	int err;
	uint32_t id = 123;
	uint8_t wr_buf[17] = {0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x6, 0x7, 0x8,
			      0x9, 0xA, 0xB, 0xC, 0xD, 0xE, 0xF, 0x42};
	uint8_t rd_buf[17];
	size_t len;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	err = bm_zms_clear(&fixture->fs);
	zassert_true(err == 0, "bm_zms_clear call failure");
	wait_for_clear();

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	err = bm_zms_write(&fixture->fs, id, wr_buf, sizeof(wr_buf));
	zassert_equal(err, sizeof(wr_buf), "bm_zms_write call failure");
	wait_for_write();

	len = bm_zms_read(&fixture->fs, id, rd_buf, sizeof(rd_buf));
	zassert_equal(len, sizeof(wr_buf), "bm_zms_read read %d bytes intead of %d", len,
		      sizeof(wr_buf));

	zassert_mem_equal(wr_buf, rd_buf, sizeof(rd_buf),
			  "RD buff should be equal to the WR buff");
}

/*
 * Test that a write which triggers GC is stored with its full length.
 */
ZTEST_F(bm_zms, test_zms_gc_write_len)
{
	int err;
	ssize_t len;
	/* Above 8 bytes, so the data is not stored in the ATE and GC moves it in blocks. */
	uint8_t wr_buf[104];
	uint8_t rd_buf[104];
	/* Written once, so GC must move it. */
	const uint32_t moved_id = 1;
	/* Rewritten until one of the writes triggers GC. */
	const uint32_t rewrite_id = 2;

	memset(wr_buf, 0xAB, sizeof(wr_buf));

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	len = bm_zms_write(&fixture->fs, moved_id, wr_buf, sizeof(wr_buf));
	wait_for_write();
	zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");

	for (int i = 0; i < 100; i++) {
		len = bm_zms_write(&fixture->fs, rewrite_id, wr_buf, sizeof(wr_buf));
		wait_for_write();
		zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");

		len = bm_zms_get_data_length(&fixture->fs, rewrite_id);
		zassert_equal(len, sizeof(wr_buf), "write %d stored %d of %d bytes", i, len,
			      sizeof(wr_buf));
	}

	/* The entry moved by GC must still be intact. */
	len = bm_zms_read(&fixture->fs, moved_id, rd_buf, sizeof(rd_buf));
	zassert_equal(len, sizeof(rd_buf), "bm_zms_read unexpected failure");
	zassert_mem_equal(wr_buf, rd_buf, sizeof(rd_buf), "moved entry changed");
}

/*
 * Test that entries moved by GC in several blocks stay intact.
 */
ZTEST_F(bm_zms, test_zms_gc_move_blocks)
{
	int err;
	ssize_t len;
	/* Above 32 bytes, so GC moves each entry in more than one block. */
	uint8_t wr_buf[104];
	uint8_t rd_buf[104];
	/* IDs 1 to moved_count are written once, so GC must move them. */
	const uint32_t moved_count = 5;
	/* Rewritten until GC moves the other entries. */
	const uint32_t rewrite_id = 10;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	/* Each moved ID is filled with its own ID value. */
	for (uint32_t id = 1; id <= moved_count; id++) {
		memset(wr_buf, id, sizeof(wr_buf));
		len = bm_zms_write(&fixture->fs, id, wr_buf, sizeof(wr_buf));
		wait_for_write();
		zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");
	}

	for (int i = 0; i < 100; i++) {
		memset(wr_buf, 0xAA, sizeof(wr_buf));
		len = bm_zms_write(&fixture->fs, rewrite_id, wr_buf, sizeof(wr_buf));
		wait_for_write();
		zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");

		for (uint32_t id = 1; id <= moved_count; id++) {
			memset(wr_buf, id, sizeof(wr_buf));
			len = bm_zms_read(&fixture->fs, id, rd_buf, sizeof(rd_buf));
			zassert_equal(len, sizeof(rd_buf), "write %d: ID %d read %d bytes", i, id,
				      len);
			zassert_mem_equal(wr_buf, rd_buf, sizeof(rd_buf), "write %d: ID %d changed",
					  i, id);
		}
	}
}

static int power_cut_write(const struct bm_storage *storage, uint32_t dest, const void *src,
			   uint32_t len, void *ctx)
{
	if (writes_left == 0) {
		struct bm_storage_evt evt = {
			.id = BM_STORAGE_EVT_WRITE_RESULT,
			.result = -EIO,
			.ctx = ctx,
		};

		bm_storage_evt_dispatch(storage, &evt);
		return 0;
	}
	if (writes_left > 0) {
		writes_left--;
	}
	return real_api->write(storage, dest, src, len, ctx);
}

/*
 * Test that mount finishes GC that a power cut stopped, and that no entry is lost.
 */
ZTEST_F(bm_zms, test_zms_gc_power_cut)
{
	int err;
	ssize_t len;
	/* Above 32 bytes, so GC moves each entry in more than one block. */
	uint8_t wr_buf[104];
	uint8_t rd_buf[104];
	/* IDs 1 to moved_count are written once, so GC must move them. */
	const uint32_t moved_count = 5;
	/* Rewritten until the next write must run GC. */
	const uint32_t rewrite_id = 10;

	real_api = fixture->config.storage_api;
	power_cut_api = *real_api;
	power_cut_api.write = power_cut_write;
	fixture->config.storage_api = &power_cut_api;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	/* Each moved ID is filled with its own ID value. */
	for (uint32_t id = 1; id <= moved_count; id++) {
		memset(wr_buf, id, sizeof(wr_buf));
		len = bm_zms_write(&fixture->fs, id, wr_buf, sizeof(wr_buf));
		wait_for_write();
		zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");
	}

	/* Fill the storage until the next write must run GC. */
	memset(wr_buf, 0xAA, sizeof(wr_buf));
	while ((fixture->fs.ate_wra >> ADDR_SECT_SHIFT) != TEST_SECTOR_COUNT - 2) {
		len = bm_zms_write(&fixture->fs, rewrite_id, wr_buf, sizeof(wr_buf));
		wait_for_write();
		zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");
	}
	while ((fixture->fs.ate_wra - fixture->fs.data_wra) >=
	       (sizeof(wr_buf) + 3 * fixture->fs.ate_size)) {
		len = bm_zms_write(&fixture->fs, rewrite_id, wr_buf, sizeof(wr_buf));
		wait_for_write();
		zassert_equal(len, sizeof(wr_buf), "bm_zms_write failed");
	}

	/* Cut the power while GC moves the entries. */
	writes_left = 10;
	bm_zms_write(&fixture->fs, rewrite_id, wr_buf, sizeof(wr_buf));
	wait_for_write();

	/* Reboot. A mount that finishes GC needs about 40 writes. */
	writes_left = 200;
	memset(&fixture->fs, 0, sizeof(fixture->fs));
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");
	writes_left = -1;

	for (uint32_t id = 1; id <= moved_count; id++) {
		memset(wr_buf, id, sizeof(wr_buf));
		len = bm_zms_read(&fixture->fs, id, rd_buf, sizeof(rd_buf));
		zassert_equal(len, sizeof(rd_buf), "ID %d read %d bytes", id, len);
		zassert_mem_equal(wr_buf, rd_buf, sizeof(rd_buf), "ID %d changed", id);
	}
}

/*
 * zms_recover_last_ate() scans allocation table slots downwards from the end
 * of a sector. As it finds external-data ATEs, their offset and aligned data
 * length establish the lower bound of that scan: slots below this boundary
 * belong to the data area and must not be interpreted as ATEs.
 *
 * An inline-data ATE following an external-data ATE must preserve that lower
 * bound. This test creates that sequence, embeds a CRC-valid ATE-shaped
 * pattern in the payload, and verifies that recovery does not scan far enough
 * to let the payload alter the recovered data write address.
 */
ZTEST_F(bm_zms, test_zms_mount_fake_ate)
{
	struct zms_ate fake_ate;
	uint8_t data[64];
	uint32_t inline_data = 0;
	int err;
	ssize_t len;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount failed: %d", err);

	/* Fill the data record with erased bytes, then embed a valid-looking ATE. */
	memset(data, fixture->fs.nvm_info->erase_value, sizeof(data));
	memset(&fake_ate, 0, sizeof(fake_ate));
	fake_ate.cycle_cnt = fixture->fs.sector_cycle;
	fake_ate.len = 256;
	fake_ate.id = 0x01000100;
	fake_ate.offset = UINT32_MAX;
	fake_ate.crc8 = crc8_ccitt(0xff,
				   (uint8_t *)&fake_ate + SIZEOF_FIELD(struct zms_ate, crc8),
				   sizeof(fake_ate) - SIZEOF_FIELD(struct zms_ate, crc8));
	memcpy(data + sizeof(fake_ate), &fake_ate, sizeof(fake_ate));

	len = bm_zms_write(&fixture->fs, TEST_DATA_ID, data, sizeof(data));
	wait_for_write();
	zassert_equal(len, sizeof(data), "bm_zms_write failed: %zd", len);

	/*
	 * The newer inline-data ATE is visited after the external-data ATE during
	 * the downward scan. It verifies that this inline ATE preserves the data
	 * boundary established by the external-data ATE.
	 */
	len = bm_zms_write(&fixture->fs, TEST_DATA_ID + 1, &inline_data, sizeof(inline_data));
	wait_for_write();
	zassert_equal(len, sizeof(inline_data), "bm_zms_write of inline data failed: %zd", len);

	/* Simulate a reboot so recovery, rather than the live cursors, is used. */
	memset(&fixture->fs, 0, sizeof(fixture->fs));
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount after reboot failed: %d", err);
	zassert_equal(fixture->fs.data_wra, sizeof(data),
		      "data payload was mistaken for an ATE: data_wra=%llx",
		      fixture->fs.data_wra);
}

/*
 * Test bm_zms_active_sector_free_space() and bm_zms_calc_free_space().
 */
ZTEST_F(bm_zms, test_bm_zms_free_space)
{
	size_t max_space_in_sector;
	size_t free_space_sector;
	size_t free_space_total;
	size_t write_len;
	ssize_t len;
	uint32_t id;
	int err;
	char write_buf[TEST_SECTOR_SIZE + 1];

	fixture->config.sector_count = 2;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_equal(err, 0, "bm_zms_mount call failure: %d", err);

	max_space_in_sector = fixture->fs.sector_size - fixture->fs.ate_size * 5;

	free_space_sector = max_space_in_sector;
	zassert_equal(free_space_sector, bm_zms_active_sector_free_space(&fixture->fs),
		      "unexpected free space in empty sector");
	free_space_total = max_space_in_sector;
	zassert_equal(free_space_total, bm_zms_calc_free_space(&fixture->fs),
		      "unexpected free space in empty filesystem");

	id = 0;

	len = bm_zms_write(&fixture->fs, id, write_buf, max_space_in_sector + 1);
	zassert_equal(len, -EINVAL, "bm_zms_write unexpected failure: %zd", len);

	do {
		write_len = free_space_total;
		len = bm_zms_write(&fixture->fs, id, write_buf, write_len);
		zassert_equal(len, write_len, "bm_zms_write failed: %zd", len);
		wait_for_write();
		zassert_equal(0, bm_zms_active_sector_free_space(&fixture->fs),
			      "expected sector to appear full");
		zassert_equal(0, bm_zms_calc_free_space(&fixture->fs),
			      "expected filesystem to appear full");

		err = bm_zms_delete(&fixture->fs, id);
		zassert_equal(err, 0, "bm_zms_delete call failure: %d", err);
		wait_for_write();
		zassert_equal(0, bm_zms_active_sector_free_space(&fixture->fs),
			      "expected sector to appear full");
		zassert_equal(free_space_total, bm_zms_calc_free_space(&fixture->fs),
			      "unexpected total free space");

		write_len -= fixture->fs.ate_size;
		while (write_len > ZMS_DATA_IN_ATE_SIZE) {
			len = bm_zms_write(&fixture->fs, id, write_buf, write_len);
			zassert_equal(len, write_len, "bm_zms_write failed: %zd (write_len %zu)",
				      len, write_len);
			wait_for_write();
			zassert_equal(ZMS_DATA_IN_ATE_SIZE,
				      bm_zms_active_sector_free_space(&fixture->fs),
				      "unexpected free space in active sector");
			zassert_equal(ZMS_DATA_IN_ATE_SIZE, bm_zms_calc_free_space(&fixture->fs),
				      "unexpected total free space");

			len = bm_zms_write(&fixture->fs, id + 1, write_buf, ZMS_DATA_IN_ATE_SIZE);
			zassert_equal(len, ZMS_DATA_IN_ATE_SIZE, "bm_zms_write failed: %zd", len);
			wait_for_write();
			zassert_equal(0, bm_zms_active_sector_free_space(&fixture->fs),
			      "expected sector to appear full");
			zassert_equal(0, bm_zms_calc_free_space(&fixture->fs),
				      "expected filesystem to appear full");

			err = bm_zms_delete(&fixture->fs, id + 1);
			zassert_equal(err, 0, "bm_zms_delete call failure: %d", err);
			wait_for_write();
			zassert_equal(0, bm_zms_active_sector_free_space(&fixture->fs),
				      "expected sector to appear full");
			zassert_equal(ZMS_DATA_IN_ATE_SIZE, bm_zms_calc_free_space(&fixture->fs),
				      "unexpected total free space");

			err = bm_zms_delete(&fixture->fs, id);
			zassert_equal(err, 0, "bm_zms_delete call failure: %d", err);
			wait_for_write();
			zassert_equal(0, bm_zms_active_sector_free_space(&fixture->fs),
				      "expected sector to appear full");
			zassert_equal(free_space_total, bm_zms_calc_free_space(&fixture->fs),
				      "unexpected total free space");

			if (write_len <= (fixture->fs.nvm_info->wear_unit + ZMS_DATA_IN_ATE_SIZE)) {
				break;
			}
			write_len -= fixture->fs.nvm_info->wear_unit;

			if (write_len <
			    (free_space_total - fixture->fs.ate_size - ZMS_DATA_IN_ATE_SIZE)) {
				break;
			}
		}

		len = bm_zms_write(&fixture->fs, id, write_buf, 1);
		zassert_equal(len, 1, "bm_zms_write failed: %zd", len);
		wait_for_write();
		id++;

		free_space_sector -= fixture->fs.ate_size;
		zassert_equal(free_space_sector, bm_zms_active_sector_free_space(&fixture->fs),
			      "unexpected free space in active sector");
		free_space_total = free_space_sector;
		zassert_equal(free_space_total, bm_zms_calc_free_space(&fixture->fs),
			      "unexpected total free space");
	} while (free_space_total > 0);

	for (uint32_t delete_id = 0; delete_id < id; delete_id++) {
		err = bm_zms_delete(&fixture->fs, delete_id);
		zassert_equal(err, 0, "bm_zms_delete call failure: %d", err);
		wait_for_write();

		free_space_total += fixture->fs.ate_size;
		zassert_equal(free_space_total, bm_zms_calc_free_space(&fixture->fs),
			      "unexpected total free space");

		if (free_space_sector == 0) {
			free_space_sector = free_space_total;
			zassert_equal(0, bm_zms_active_sector_free_space(&fixture->fs),
				      "unexpected free space in active sector");
		} else {
			free_space_sector -= fixture->fs.ate_size;
			zassert_equal(free_space_sector,
				      bm_zms_active_sector_free_space(&fixture->fs),
				      "unexpected free space in active sector");
		}
	}
	zassert_equal(free_space_total, max_space_in_sector, "expected file system to be empty");
}

static struct bm_zms_fs *cycle_fs;
static uint8_t cycle_expected;
static bool cycle_changed;

static int cycle_check_read(const struct bm_storage *storage, uint32_t src, void *dest,
			    uint32_t len)
{
	if (cycle_fs && (cycle_fs->sector_cycle != cycle_expected)) {
		cycle_changed = true;
	}
	return real_api->read(storage, src, dest, len);
}

/*
 * Test that bm_zms_calc_free_space() does not change fs->sector_cycle while it runs.
 * A write step can run in an interrupt during the call, and it builds its ATE with
 * fs->sector_cycle.
 */
ZTEST_F(bm_zms, test_zms_calc_free_space_keeps_cycle)
{
	int err;
	ssize_t len;
	uint32_t data = 1;

	real_api = fixture->config.storage_api;
	power_cut_api = *real_api;
	power_cut_api.read = cycle_check_read;
	fixture->config.storage_api = &power_cut_api;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_true(err == 0, "bm_zms_mount call failure");

	len = bm_zms_write(&fixture->fs, 1, &data, sizeof(data));
	wait_for_write();
	zassert_equal(len, sizeof(data), "bm_zms_write failed");

	/* Each storage read during the call checks fs->sector_cycle. */
	cycle_expected = fixture->fs.sector_cycle;
	cycle_changed = false;
	cycle_fs = &fixture->fs;
	len = bm_zms_calc_free_space(&fixture->fs);
	cycle_fs = NULL;

	zassert_true(len >= 0, "bm_zms_calc_free_space failed: %d", len);
	zassert_false(cycle_changed, "fs->sector_cycle changed during bm_zms_calc_free_space()");
}

/* Cuts the power at the write of the sector 1 empty ATE. */
static int header_cut_write(const struct bm_storage *storage, uint32_t dest, const void *src,
			    uint32_t len, void *ctx)
{
	if (dest == (2 * TEST_SECTOR_SIZE - sizeof(struct zms_ate))) {
		writes_left = 0;
	}
	return power_cut_write(storage, dest, src, len, ctx);
}

/*
 * Test that mount opens the write sector again if a power cut stopped it from being
 * opened. Otherwise new entries are written with an invalid cycle and cannot be read.
 */
ZTEST_F(bm_zms, test_zms_power_cut_opening_sector)
{
	int err;
	ssize_t len;
	uint32_t data = 0;

#if defined(CONFIG_BOARD_NATIVE_SIM)
	/* Storage of a new device. bm_zms_clear() leaves sector 1 already opened. */
	memset(mem, 0xFF, sizeof(mem));
#else
	ztest_test_skip();
#endif

	real_api = fixture->config.storage_api;
	power_cut_api = *real_api;
	power_cut_api.write = header_cut_write;
	fixture->config.storage_api = &power_cut_api;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount failed: %d", err);

	/* Fill sector 0 until bm_zms moves to sector 1, where the power cut happens. */
	while ((fixture->fs.ate_wra >> ADDR_SECT_SHIFT) == 0) {
		bm_zms_write(&fixture->fs, TEST_DATA_ID, &data, sizeof(data));
		wait_for_write();
		data++;
	}

	/* Reboot, with no more power cuts. */
	writes_left = -1;
	power_cut_api.write = power_cut_write;
	memset(&fixture->fs, 0, sizeof(fixture->fs));
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount after reboot failed: %d", err);
	data = 1234;
	len = bm_zms_write(&fixture->fs, TEST_DATA_ID + 1, &data, sizeof(data));
	wait_for_write();
	zassert_equal(len, sizeof(data), "bm_zms_write failed: %zd", len);

	data = 0;
	len = bm_zms_read(&fixture->fs, TEST_DATA_ID + 1, &data, sizeof(data));
	zassert_equal(len, sizeof(data), "bm_zms_read failed: %zd", len);
	zassert_equal(data, 1234, "read %u", data);
}

/*
 * Test that deleted entries stay deleted after the 8-bit sector cycle wraps.
 * Closing a sector must fill all unused ATE slots with junk, otherwise old ATEs in
 * the gap become valid again when the sector cycle returns to their value.
 */
ZTEST_F(bm_zms, test_zms_close_gap_deleted_entries)
{
#if defined(CONFIG_BOARD_NATIVE_SIM)
	const uint32_t first_id = 1000;
	const uint32_t count = 50;
	/* Sector 0 is reused once per round, so its cycle returns after 256 rounds. */
	const uint32_t cycle_rounds = 256;
	const uint32_t max_writes = 10000;
	uint8_t big[250];
	uint32_t value;
	uint32_t writes = 0;
	uint32_t rounds = 0;
	uint64_t prev_sector;
	ssize_t len;
	int err;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount call failure");

	for (uint32_t id = first_id; id < first_id + count; id++) {
		value = id;
		len = bm_zms_write(&fixture->fs, id, &value, sizeof(value));
		wait_for_write();
		zassert_equal(len, sizeof(value), "bm_zms_write failed");
	}

	for (uint32_t id = first_id; id < first_id + count; id++) {
		err = bm_zms_delete(&fixture->fs, id);
		wait_for_write();
		zassert_ok(err, "bm_zms_delete call failure");
	}

	/* Large writes close each sector with a gap, until sector 0 has its cycle again. */
	memset(big, 0x42, sizeof(big));
	prev_sector = fixture->fs.ate_wra >> ADDR_SECT_SHIFT;

	while (rounds < cycle_rounds) {
		zassert_true(writes++ < max_writes, "sector 0 was not reused %u times",
			     cycle_rounds);

		len = bm_zms_write(&fixture->fs, 1, big, sizeof(big));
		wait_for_write();
		zassert_equal(len, sizeof(big), "bm_zms_write failed");

		if (((fixture->fs.ate_wra >> ADDR_SECT_SHIFT) == 0) && (prev_sector != 0)) {
			rounds++;
		}
		prev_sector = fixture->fs.ate_wra >> ADDR_SECT_SHIFT;
	}

	/* Reboot, so mount recovers the newest entries from flash. */
	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount call failure");

	for (uint32_t id = first_id; id < first_id + count; id++) {
		len = bm_zms_read(&fixture->fs, id, &value, sizeof(value));
		zassert_equal(len, -ENOENT, "deleted id %u is readable again", id);
	}

	/* The live entry must be intact. */
	len = bm_zms_read(&fixture->fs, 1, big, sizeof(big));
	zassert_equal(len, sizeof(big), "bm_zms_read unexpected failure");
#else
	/* About 3000 writes would wear the RRAM. */
	ztest_test_skip();
#endif
}

/*
 * Test that an entry stays gone after the sector cycle wraps from repeated clears.
 */
ZTEST_F(bm_zms, test_zms_clear_cycle_wrap)
{
#if defined(CONFIG_BOARD_NATIVE_SIM)
	const uint32_t id = 7;
	const uint32_t clears = 256;
	uint32_t value = 0xA5A5A5A5;
	ssize_t len;
	int err;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount call failure");

	len = bm_zms_write(&fixture->fs, id, &value, sizeof(value));
	wait_for_write();
	zassert_equal(len, sizeof(value), "bm_zms_write failed");

	for (uint32_t i = 0; i < clears; i++) {
		err = bm_zms_clear(&fixture->fs);
		wait_for_clear();
		zassert_ok(err, "bm_zms_clear call failure");

		err = bm_zms_mount(&fixture->fs, &fixture->config);
		wait_for_mount();
		zassert_ok(err, "bm_zms_mount call failure");

		len = bm_zms_read(&fixture->fs, id, &value, sizeof(value));
		zassert_equal(len, -ENOENT, "id %u is readable after clear %u", id, i + 1);
	}
#else
	/* 256 clears would wear the RRAM. */
	ztest_test_skip();
#endif
}

/*
 * Test that a write is rejected while a clear is queued.
 */
ZTEST_F(bm_zms, test_zms_write_after_clear)
{
	uint32_t value = 0x12345678;
	ssize_t len;
	int err;

	err = bm_zms_mount(&fixture->fs, &fixture->config);
	wait_for_mount();
	zassert_ok(err, "bm_zms_mount call failure");

	err = bm_zms_clear(&fixture->fs);
	zassert_ok(err, "bm_zms_clear call failure");

	len = bm_zms_write(&fixture->fs, 1, &value, sizeof(value));
	zassert_equal(len, -EACCES, "bm_zms_write accepted during clear, returned %d", len);

	wait_for_clear();
}
