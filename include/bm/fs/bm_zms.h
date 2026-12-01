/* Copyright (c) 2018 Laczen
 * Copyright (c) 2024 BayLibre SAS
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * BM_ZMS: Bare Metal Zephyr Memory Storage
 */
#ifndef ZEPHYR_INCLUDE_FS_BM_ZMS_H_
#define ZEPHYR_INCLUDE_FS_BM_ZMS_H_

#include <sys/types.h>
#include <zephyr/sys/atomic.h>
#include <stdbool.h>
#include <bm/storage/bm_storage.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bm_zms Bare Metal Zephyr Memory Storage (ZMS)
 * @ingroup file_system_storage
 * @{
 * @}
 */

/**
 * @defgroup bm_zms_data_types BM_ZMS data types
 * @ingroup bm_zms
 * @{
 */

/** BM_ZMS event IDs. */
enum bm_zms_evt_type {
	/** Event if an internal error happened before queuing an operation. */
	BM_ZMS_EVT_NONE,
	/** Event for @ref bm_zms_mount. */
	BM_ZMS_EVT_MOUNT,
	/** Event for @ref bm_zms_write. */
	BM_ZMS_EVT_WRITE,
	/** Event for @ref bm_zms_delete. */
	BM_ZMS_EVT_DELETE,
	/** Event for @ref bm_zms_clear. */
	BM_ZMS_EVT_CLEAR,
};

/**@brief A BM_ZMS event. */
struct bm_zms_evt {
	/** The event type. See @ref bm_zms_evt_type. */
	enum bm_zms_evt_type evt_type;
	/** The result of the operation related to this event.
	 *  The operation might have failed for one of the following
	 *  reasons:
	 *  -ENOSPC:  There is no free space in non-volatile storage.
	 *  -EIO:     Internal BM_ZMS error.
	 *  -ENOTSUP: The BM_ZMS version is not supported.
	 *  -ENOEXEC: Bad BM_ZMS format.
	 *  -EFAULT:  Bad sector layout.
	 *  -ENOMEM:  The internal queue buffer is full.
	 */
	int result;
	/** The ID of the entry as specified in the corresponding
	 *  write/delete operation.
	 */
	uint32_t id;
};

/** Init flags. */
struct bm_zms_init_flags {
	/** true when the storage is initialized. */
	volatile bool initialized;
	/** true when initialization is ongoing. */
	volatile bool initializing;
} __packed;

/**
 * @brief Bare Metal ZMS event handler function prototype.
 *
 * @param evt The event.
 */
typedef void (*bm_zms_evt_handler_t)(const struct bm_zms_evt *evt);

/** Zephyr Memory Storage file system structure */
struct bm_zms_fs {
	/** File system offset in non-volatile storage. */
	off_t offset;
	/** Allocation Table Entry (ATE) write address.
	 * Addresses are stored as `uint64_t`:
	 * - high 4 bytes correspond to the sector.
	 * - low 4 bytes are the offset in the sector.
	 */
	uint64_t ate_wra;
	/** Allocation Table Entry (ATE) read address. */
	uint64_t ate_ra;
	/** Data write address */
	uint64_t data_wra;
	/** Storage system is split into sectors. The sector size must be a multiple of
	 *  `erase-block-size` if the device has erase capabilities.
	 */
	uint32_t sector_size;
	/** Number of sectors in the file system. */
	uint32_t sector_count;
	/** Current cycle counter of the active sector (pointed to by `ate_wra`). */
	uint8_t sector_cycle;
	/** Flags indicating if the file system is initialized. */
	struct bm_zms_init_flags init_flags;
	/** Size of an Allocation Table Entry. */
	size_t ate_size;
	/** BM Storage instance for asynchronous writes. */
	struct bm_storage zms_bm_storage;
	/** Cached pointer to the NVM information. */
	const struct bm_storage_info *nvm_info;
	/** Number of writes currently handled by the storage system. */
	atomic_t ongoing_writes;
	/** Event handler for propagating events. */
	bm_zms_evt_handler_t evt_handler;
#if CONFIG_BM_ZMS_LOOKUP_CACHE
	/** Lookup table used to cache ATE addresses of written IDs. */
	uint64_t lookup_cache[CONFIG_BM_ZMS_LOOKUP_CACHE_SIZE];
#endif
};

/** Configuration for Zephyr Memory Storage file system structure initialization. */
struct bm_zms_fs_config {
	/** File system offset in non-volatile storage. */
	off_t offset;
	/** Storage system is split into sectors. The sector size must be a multiple of
	 *  `erase-block-size` if the device has erase capabilities.
	 */
	uint32_t sector_size;
	/** Number of sectors in the file system. */
	uint32_t sector_count;
	/** Event handler for propagating events. */
	bm_zms_evt_handler_t evt_handler;
	/** Storage API implementation */
	const struct bm_storage_api *storage_api;
};

/**
 * @}
 */

/**
 * @defgroup bm_zms_high_level_api Bare Metal ZMS API
 * @ingroup bm_zms
 * @{
 */

/**
 * @brief Mount a BM_ZMS file system.
 *
 * @note Once the mount operation is completed, a @ref BM_ZMS_EVT_MOUNT event will be propagated
 *       to the configured event handler.
 *
 * @param fs Pointer to the file system.
 * @param config Pointer to the configuration for file system initialization.
 *
 * @retval 0 If the initialization is queued successfully.
 * @retval -EFAULT if @p fs or @p config are NULL.
 * @retval -ENOMEM if the internal fifo is full.
 * @retval -EBUSY if an initialization is already executing.
 * @retval -EINVAL if any of the sector layout is invalid.
 * @retval -EIO if the backend storage initialization failed.
 */
int bm_zms_mount(struct bm_zms_fs *fs, const struct bm_zms_fs_config *config);

/**
 * @brief Clear the BM_ZMS file system from device. The BM_ZMS file system must be re-mounted after
 * this operation.
 *
 * @note Once the clear operation is completed, a @ref BM_ZMS_EVT_CLEAR event will be propagated
 *       to the configured event handler.
 *
 * @param fs Pointer to the file system.
 *
 * @retval 0 if the clear operation is queued successfully.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if @p fs is not mounted.
 * @retval -EIO if there is an internal error.
 */
int bm_zms_clear(struct bm_zms_fs *fs);

/**
 * @brief Write an entry to the file system.
 *
 * @note  When the `len` parameter is equal to `0` the entry is effectively removed (it is
 * equivalent to calling @ref bm_zms_delete()). It is not possible to distinguish between a
 * deleted entry and an entry with data of length 0.
 * Once the write operation is completed, a @ref BM_ZMS_EVT_WRITE event will be propagated
 * to the configured event handler.
 *
 * @param fs Pointer to the file system.
 * @param id ID of the entry to be written.
 * @param data Pointer to the data to be written.
 * @param len Number of bytes to be written (maximum 64 KiB).
 *
 * @return Number of bytes queued for write. On success, it will be equal to the number of bytes
 *         requested to be written or 0.
 *         On error, returns negative value of error codes defined in `errno.h`.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 * @retval -EIO if there is an internal error.
 * @retval -EINVAL if @p len is invalid.
 */
ssize_t bm_zms_write(struct bm_zms_fs *fs, uint32_t id, const void *data, size_t len);

/**
 * @brief Delete an entry from the file system.
 *
 * @note Once the delete operation is completed, a @ref BM_ZMS_EVT_DELETE event will be propagated
 *       to the configured event handler.
 *
 * @param fs Pointer to the file system.
 * @param id ID of the entry to be deleted.
 *
 * @retval 0 if the delete operation is queued.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 * @retval -EIO if there is an internal error.
 */
int bm_zms_delete(struct bm_zms_fs *fs, uint32_t id);

/**
 * @brief Read an entry from the file system.
 *
 * @param fs Pointer to the file system.
 * @param id ID of the entry to be read.
 * @param data Pointer to data buffer.
 * @param len Number of bytes to read at most.
 *
 * @return Number of bytes read. On success, it will be equal to the number of bytes requested
 *         to be read or less than that if the stored data has a smaller size than the requested
 *         one.
 *         On error, returns negative value of error codes defined in `errno.h`.
 * @retval Number of bytes read (> 0) on success.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 * @retval -EIO if there is a memory read/write error.
 * @retval -ENOENT if there is no entry with the given @p id.
 */
ssize_t bm_zms_read(struct bm_zms_fs *fs, uint32_t id, void *data, size_t len);

/**
 * @brief Read a history entry from the file system.
 *
 * @param fs Pointer to the file system.
 * @param id ID of the entry to be read.
 * @param data Pointer to data buffer.
 * @param len Number of bytes to be read.
 * @param cnt History counter: 0: latest entry, 1: one before latest ...
 *
 * @return Number of bytes read. On success, it will be equal to the number of bytes requested
 *         to be read. When the return value is larger than the number of bytes requested to read
 *         this indicates not all bytes were read, and more data is available.
 *         On error, returns negative value of error codes defined in `errno.h`.
 * @retval Number of bytes read (> 0) on success.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 * @retval -EIO if there is a memory read/write error.
 * @retval -ENOENT if there is no entry with the given @p id and history counter.
 */
ssize_t bm_zms_read_hist(struct bm_zms_fs *fs, uint32_t id, void *data, size_t len, uint32_t cnt);

/**
 * @brief Gets the length of the data that is stored in an entry with a given `id`
 *
 * @param fs Pointer to the file system.
 * @param id ID of the entry whose data length to retrieve.
 *
 * @return Data length contained in the ATE. On success, it will be equal to the number of bytes
 *         in the ATE. On error, returns negative value of error codes defined in `errno.h`.
 * @retval Length of the entry with the given @p id (> 0) on success.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 * @retval -EIO if there is a memory read/write error.
 * @retval -ENOENT if there is no entry with the given @p id and history counter.
 */
ssize_t bm_zms_get_data_length(struct bm_zms_fs *fs, uint32_t id);

/**
 * @brief Calculate the available free space in the file system.
 *
 * @param fs Pointer to the file system.
 *
 * @return Number of free bytes. On success, it will be equal to the number of bytes that can
 *         still be written to the file system.
 *         Calculating the free space is a time-consuming operation, especially on SPI flash.
 *         On error, returns negative value of error codes defined in `errno.h`.
 * @retval Number of free bytes (>= 0) on success.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 * @retval -EBUSY if a write or delete operation is in progress.
 * @retval -EIO if there is a memory read/write error.
 */
ssize_t bm_zms_calc_free_space(struct bm_zms_fs *fs);

/**
 * @brief Tells how much contiguous free space remains in the currently active BM_ZMS sector.
 *
 * @param fs Pointer to the file system.
 *
 * @retval Number of free bytes (>= 0) in the current active sector. On success, it will be equal
 *         to the number of bytes that can be written without automatically advancing to the
 *         next sector.
 * @retval -EFAULT if @p fs is NULL.
 * @retval -EACCES if BM_ZMS is still not initialized.
 */
ssize_t bm_zms_active_sector_free_space(struct bm_zms_fs *fs);

/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_FS_BM_ZMS_H_ */
