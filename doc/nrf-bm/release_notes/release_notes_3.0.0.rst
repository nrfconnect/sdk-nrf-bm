.. _nrf_bm_release_notes_300:

Release Notes for |BMlong| v3.0.0
#################################

|BMshort| v3.0.0 is a major release that updates the SoftDevices to v11.0.0, adds experimental support for new SoCs, and introduces Memfault integration, soft peripherals, and several new libraries and samples.
This release is based on the |NCS| v3.4.3.

Highlights
**********

* Updated the S115 and S145 SoftDevices to v11.0.0.
  See the :ref:`SoftDevice release notes <softdevice_docs>` for details.
* Added experimental support for the nRF54LC10A SoC on the `nRF54LC10 DK`_, and for the nRF54LS05A SoC, emulated on the `nRF54LS05 DK`_.
  For more details regarding the maturity of features on those SoCs, refer to :ref:`bm_software_maturity`.
* Added Memfault integration, including the :ref:`lib_ble_service_mds` service for exporting Memfault diagnostic data over Bluetooth® LE, and the :ref:`ble_mds_sample` sample.
  See :ref:`memfault_bm` for details.
* Added the soft peripheral subsystem with support for the sQSPI, sCAN, and sEMMC soft peripherals, together with the :ref:`sQSPI_sample` sample.
  See :ref:`ug_bm_softperipheral` for details.
* Added the :ref:`lib_bm_spi_mngr` library and new peripheral samples, including the :ref:`radio_test` sample.
* Improved the robustness of the :ref:`lib_bm_zms` library with a number of fixes related to power loss, garbage collection, and free space calculation.
* Strengthened the default Bluetooth LE security settings.
  Samples that use the :ref:`lib_peer_manager` library now enable LE Secure Connections (LESC), request Man-In-The-Middle (MITM) protection, and use a minimum encryption key size of 16 bytes.
  The :ref:`lib_peer_manager` library now generates a new ECC key pair for each pairing procedure by default.

Supported hardware
******************

|BMshort| v3.0.0 provides a set of samples for the following development kits of the nRF54L Series:

* `nRF54L15 DK`_ - with build targets supporting three SoCs: `nRF54L15`_, `nRF54L10`_, and `nRF54L05`_.
* `nRF54LC10 DK`_, supporting the nRF54LC10A SoC.
* `nRF54LM20 DK`_, supporting the `nRF54LM20A`_ SoC.
* `nRF54LS05 DK`_, supporting the `nRF54LS05B`_ SoC, and the nRF54LS05A SoC through emulation.
* `nRF54LV10 DK`_, supporting the `nRF54LV10A`_ SoC.

SoftDevice variants
*******************

This release includes two versions of the SoftDevice, the Nordic Bluetooth LE protocol stack used on the nRF54L DKs.
Both SoftDevices have been updated to **v11.0.0** in this release:

* **S115** - Supports the peripheral role only.
  Recommended for memory-constrained peripheral-only applications.

* **S145** - Supports both peripheral and central roles, and allows a higher number of simultaneous connections.
  Recommended for applications that act as a central, or that need to handle more than one connection.

Separate documentation and API references are provided for each SoC-specific variant of the S115 and S145 SoftDevices (nRF54L15, nRF54LM20, nRF54LS05, and nRF54LV10 and nRF54LC10).
See :ref:`softdevice_docs` and :ref:`nrf_bm_api` for details.

Release tag
***********

The release tag for the |BMshort| manifest repository is **v3.0.0**.
Check the :file:`west.yml` file for the corresponding tags in the project repositories.

To use this release, install it using |nRFVSC| by following the instructions in :ref:`install_nrf_bm`.

Alternatively, check out the tag in the manifest repository, run ``west config manifest.path nrf-bm``, and then ``west update``.

This release of |BMshort| is based on the |NCS| **v3.4.3**.

IDE and tool support
********************

`nRF Connect for Visual Studio Code`_ is the recommended IDE for |BMshort| v3.0.0.
See the :ref:`Installation <install_nrf_bm>` section for more information about supported operating systems and toolchain.

Changelog
*********

The following sections provide detailed lists of changes by component.

S115 SoftDevice
===============

* Updated the SoftDevice to v11.0.0.
  See the :ref:`SoftDevice release notes <softdevice_docs>` for details.
* Renamed the :file:`components/softdevice/nrf54lv` folder to :file:`components/softdevice/nrf54lv_nrf54lc`.

S145 SoftDevice
===============

* Updated the SoftDevice to v11.0.0.
  See the :ref:`SoftDevice release notes <softdevice_docs>` for details.
* Renamed the :file:`components/softdevice/nrf54lv` folder to :file:`components/softdevice/nrf54lv_nrf54lc`.

SoftDevice Handler
==================

* Fixed:

  * An issue where using the :kconfig:option:`CONFIG_NRF_SDH_LOG_SD_INFO` Kconfig option for MCUboot board targets would log invalid SoftDevice version data.
    The logging now takes the SoftDevice partition offset into account for those board targets.
  * An issue where the SoftDevice handler did not clear its in-progress state after a failed enable or disable operation.
    Subsequent enable or disable requests then incorrectly returned ``-EINPROGRESS``.
  * A build assert that placed an incorrect constraint on the combination of the :kconfig:option:`CONFIG_NRF_SDH_BLE_PERIPHERAL_LINK_COUNT`, :kconfig:option:`CONFIG_NRF_SDH_BLE_CENTRAL_LINK_COUNT`, and :kconfig:option:`CONFIG_NRF_SDH_BLE_TOTAL_LINK_COUNT` Kconfig options.
    The build assert has been removed.

Boards
======

* Added:

  * Support for the nRF54LS05A SoC, emulated on the `nRF54LS05 DK`_ through the ``bm_nrf54ls05dk/nrf54ls05a/cpuapp/*`` board targets.
  * Support for the nRF54LC10A SoC, running on the `nRF54LC10 DK`_ (PCA10226) through the ``bm_nrf54lc10dk/nrf54lc10a/cpuapp/*`` board targets.
  * ``BOARD_EXTERNAL_MEMORY_*`` macros to the :file:`board-config.h` file of the ``bm_nrf54l15dk`` and ``bm_nrf54lm20dk`` board targets (SPIM instance, SCK/MOSI/MISO/CS, and WP#/RST# strap pins) for on-board SPI external flash.
    Other |BMshort| development kits do not have external flash memory on the board, so their :file:`board-config.h` files omit these macros.
  * ``BOARD_APP_SPIM_*`` and ``BOARD_APP_SPIS_*`` macros to the :file:`board-config.h` file of the board targets, used by the :ref:`bm_spi_sample` sample.

* Updated:

  * All boards to use ``zephyr,mapped-partition`` instead of ``zephyr,fixed-partitions`` and ``zephyr,fixed-subpartitions``.
    When referencing partition nodes, the code now uses ``PARTITION_*`` macros instead of ``DT_*`` and ``FIXED_PARTITION_*`` macros.
    The use of the :kconfig:option:`CONFIG_FLASH_LOAD_OFFSET` Kconfig option is also replaced by ``PARTITION_*`` macros.
  * All boards to use specific J-Link devices for the nRF54L Series devices instead of the generic Cortex-M33 device.
    This improves debugging in |VSC|.
  * The board definitions to require one fewer board qualifier, following the changes in upstream Zephyr.
  * The emulated board targets to include errata that were previously not applied due to unexpected values in FICR.

* Removed the override for ``cpuapp_rram`` size for all boards, as RRAM is no longer reserved for the RISC-V core by default.

Build and configuration system
==============================

* Updated:

  * The |NCS| version that |BMshort| is based on from v3.3.0 to v3.4.3.
  * The :file:`west.yml` file to add ``memfault-firmware-sdk`` to the |NCS| manifest allowlist.
  * The :file:`zephyr/module.yml` file to declare a build dependency on ``memfault-firmware-sdk``.
  * The nrfx Kconfig options to align with upstream Zephyr.
    The per-instance ``CONFIG_NRFX_GPIOTE<n>`` Kconfig options (for example, ``CONFIG_NRFX_GPIOTE20``) have been replaced by the :kconfig:option:`CONFIG_NRFX_GPIOTE` Kconfig option.
    Update your application and custom board configurations accordingly.

* Disabled the deprecated :kconfig:option:`CONFIG_NRF_PLATFORM_LUMOS` Kconfig option by default to remove a build warning.

Bootloader
==========

* Added a build warning when the default MCUboot signing key is used to generate the KMU key file with the :kconfig:option:`SB_CONFIG_BM_BOOTLOADER_MCUBOOT_GENERATE_DEFAULT_KMU_KEYFILE` sysbuild Kconfig option.

* Fixed an issue where the :kconfig:option:`SB_CONFIG_BM_BOOT_BOOTCONF_LOCK_WRITES` sysbuild Kconfig option could not be enabled on the nRF54LM20A and nRF54LS05B SoCs.

DFU
===

* Updated:

  * The installer application to prevent out-of-bounds reads and writes of the new firmware image.
  * The image management to check that the destination addresses of an image upload are within bounds and do not overflow.

* Fixed:

  * An issue where an interrupted image upload left the hash of the previous image in place.
    DFU clients then reported the previous image as already present and skipped the upload, leaving a broken image.
    The image management now erases the image tail when a new upload starts.
  * An issue where data left in the write buffer from a previous image upload could be written into a new image.

Subsystems
==========

Storage
-------

* :ref:`lib_storage`:

  * Updated the SoftDevice storage backend to return ``-EBUSY`` instead of ``-ENOMEM`` when the operation queue is full.

  * Fixed a SoftDevice backend issue where a write queued from an interrupt could remain pending until another operation or SoC event started the queue again.

Filesystem
----------

* :ref:`lib_bm_zms`:

  * Fixed:

    * An issue where a failing operation result would not be cleared before processing the next operation.
    * An issue where a write operation after garbage collection could write the data with incorrect length.
    * An issue with how the data write pointer was moved during the garbage collection step, which could result in loss of entries.
    * An issue with initialization where the device could get stuck in the garbage collection step.
    * An issue with initialization where entry data could be read as an allocation table entry, which could result in reading incorrect values.
    * An issue where the :c:func:`bm_zms_calc_free_space` and the :c:func:`bm_zms_active_sector_free_space` functions returned incorrect sizes for the remaining free space.
    * An issue where calling the :c:func:`bm_zms_calc_free_space` function during a write operation could result in the loss of the write.
    * An issue with initialization where a power loss while opening a new sector could make new entries unreadable.
    * An issue where closing a sector filled only one unused allocation table entry (ATE) slot with junk data.
      Old ATEs in the remaining unused slots could become valid again when the sector cycle counter wrapped, which made deleted or overwritten entries readable again.
      The sector close now fills all unused ATE slots.
    * An issue where the :c:func:`bm_zms_clear` function did not erase the sectors.
      After repeated clears, the sector cycle counter wrapped and cleared entries became readable again.
      The function now erases all sectors.
    * An issue where a write queued right after the :c:func:`bm_zms_clear` function call reported success but was lost.

Memfault
--------

* Added Memfault platform support in :file:`subsys/memfault/`:

  * The :kconfig:option:`CONFIG_BM_MEMFAULT_LOCK` Kconfig option, which provides an ``irq_lock()``-based implementation of ``memfault_lock()`` and ``memfault_unlock()`` for builds without Zephyr multithreading.
    The option is enabled by default when ``NCS_BM && MEMFAULT && !MULTITHREADING``.
    Enabling this option also excludes the ``k_mutex``-based :file:`memfault_platform_lock.c` file of the Memfault SDK from the build, so that Memfault links without :kconfig:option:`CONFIG_MULTITHREADING`.

Soft peripherals
----------------

* Added the soft peripheral subsystem with support for the sQSPI, sCAN, and sEMMC soft peripherals.
  Select a soft peripheral using the :kconfig:option:`CONFIG_BM_SOFTPERIPHERAL_SQSPI`, :kconfig:option:`CONFIG_BM_SOFTPERIPHERAL_SCAN`, or :kconfig:option:`CONFIG_BM_SOFTPERIPHERAL_SEMMC` Kconfig option.
  See :ref:`ug_bm_softperipheral` for details.

Libraries
=========

* Added the :ref:`lib_bm_spi_mngr` library for queued SPI controller transactions on a single SPIM instance.
  Enable it using the :kconfig:option:`CONFIG_BM_SPI_MNGR` Kconfig option.
  See :ref:`lib_bm_spi_mngr` for an overview and :ref:`SPI transaction manager API reference <api_bm_spi_mngr>` for the full API.

* :ref:`lib_ble_conn_params` library:

  * Added:

    * Support for selecting more than one PHY mode (1M, 2M, and Coded) when setting the PHY mode preference with Kconfig.
    * Support for the :c:macro:`BLE_GAP_EVT_CONN_PARAM_UPDATE_REQUEST` SoftDevice event.

  * Updated:

    * The :c:func:`ble_conn_params_phy_radio_mode_set` function to return :c:macro:`NRF_ERROR_INVALID_PARAM` if the ``phy_pref`` parameter contains PHY modes not supported by the SoftDevice.
    * The :c:func:`ble_conn_params_override` function to allow runtime overrides of the acceptable connection parameter window used when validating peripheral requests to change the connection parameters.
      Previously, this window was set statically by Kconfig options and was not possible to override at runtime.

  * Fixed:

    * An issue where the :c:func:`ble_conn_params_phy_radio_mode_get` function would incorrectly return the PHY mode mask of a pending update rather than the currently active PHY mode if a PHY update initiated by the :c:func:`ble_conn_params_phy_radio_mode_set` function was still in progress.
    * An issue where the SoftDevice define :c:macro:`BLE_GAP_PHYS_SUPPORTED` was used instead of the PHY preferences set with Kconfig when initiating or responding to a PHY update procedure.

  * Removed the ``CONFIG_BLE_CONN_PARAMS_PHY`` Kconfig option.
    The PHY mode preference Kconfig options are no longer part of a choice, and the mapping to the SoftDevice PHY mode mask is now done in the library source.

* :ref:`lib_ble_adv` library:

  * Added the :c:func:`ble_adv_data_manufacturer_data_find` function to locate manufacturer-specific data in an advertising payload and prefix-match it against a target value.

  * Updated the library to enter idle mode when a connection is established, so that the :c:func:`ble_adv_stop` function returns success when advertising has already stopped.

* :ref:`lib_ble_scan` library:

  * Added:

    * Support for filtering by manufacturer-specific data using the :c:macro:`BLE_SCAN_MANUFACTURER_DATA_FILTER` filter type.
    * The :kconfig:option:`CONFIG_BLE_SCAN_MANUFACTURER_DATA_COUNT` and :kconfig:option:`CONFIG_BLE_SCAN_MANUFACTURER_DATA_MAX_LEN` Kconfig options to configure the manufacturer data filter capacity and maximum payload length.

  * Updated:

    * The :c:member:`ble_scan_filter_data.addr_filter.addr` and :c:member:`ble_scan_filter_data.name_filter.name` fields of the :c:struct:`ble_scan_filter_data` structure to be ``const``.
    * The connection parameter Kconfig defaults to align with the Kconfig defaults in the :ref:`lib_ble_conn_params` library.
    * The :c:macro:`BLE_SCAN_CONN_PARAMS_DEFAULT` macro to use the :kconfig:option:`CONFIG_BLE_SCAN_SUPERVISION_TIMEOUT` Kconfig option for the supervision timeout.
    * The :kconfig:option:`CONFIG_BLE_SCAN_NAME_MAX_LEN` and :kconfig:option:`CONFIG_BLE_SCAN_SHORT_NAME_MAX_LEN` Kconfig options to include the NULL terminator in the maximum name length.

  * Fixed possible out-of-bounds reads and false matches by replacing the use of the ``strlen()`` and ``strcmp()`` functions with the ``strnlen()`` and ``strncmp()`` functions, respectively.

* :ref:`lib_peer_manager` library:

  * Added:

    * The :c:enumerator:`PM_EVT_LESC_ECC_KEYPAIR_RENEWED` event, which notifies the application that the ECC key pair and the OOB data have changed.
    * The :c:func:`nrf_ble_lesc_keypair_renew_request` function for requesting that the ECC key pair is renewed from the :c:func:`nrf_ble_lesc_request_handler` function.

  * Updated:

    * The :c:func:`pm_init` function to clear the list of event handlers registered with the :c:func:`pm_register` function.
    * The :c:func:`pm_init` function to clear the default security parameters set with the :c:func:`pm_sec_params_set` function.
    * The :c:func:`pm_register` function to return ``NRF_ERROR_NULL`` when the event handler parameter is ``NULL``.
      The check was documented but was missing.
    * The LESC key agreement handling to clear the static RAM copy of the ECDH shared secret after the secret has been handed over to the SoftDevice using the :c:func:`sd_ble_gap_lesc_dhkey_reply` function.
    * The :kconfig:option:`CONFIG_PM_LESC_GENERATE_NEW_KEYS` Kconfig option to be enabled by default.
      This option forces the use of a new ECC key pair for each pairing procedure.
    * The :file:`peer_manager_handler.c` file with missing logging and asserts where the ``APP_ERROR_CHECK`` macro was used in the nRF5 SDK.
    * The sources of the :c:enumerator:`PM_EVT_CONN_SEC_CONFIG_REQ` event to fill the peer ID field.
      Use the value of the peer ID field instead of calling the :c:func:`pm_peer_id_get` function when handling this event.
    * The write buffer release function in the peer database submodule to erase the contents of the write buffer record on release.
    * The LESC module to renew the ECC key pair from the :c:func:`nrf_ble_lesc_request_handler` function to avoid calling PSA API functions from ISR.
      Following this change, the peer OOB data handler registered with the :c:func:`nrf_ble_lesc_peer_oob_data_handler_set` function is no longer called from ISR and is instead called as part of the :c:func:`nrf_ble_lesc_request_handler` function.
    * The :c:func:`nrf_ble_lesc_request_handler` function to no longer return an error when the peer disconnects while the DH key is being computed.
    * The validation of security parameters to accept the OOB flag without MITM protection, and MITM protection without I/O capabilities, as allowed by the Bluetooth Core Specification.

  * Deprecated the :c:func:`nrf_ble_lesc_keypair_generate` and the :c:func:`nrf_ble_lesc_own_oob_data_generate` functions.
    Use the :c:func:`nrf_ble_lesc_keypair_renew_request` function and the :c:enumerator:`PM_EVT_LESC_ECC_KEYPAIR_RENEWED` event instead when you need to regenerate the ECC key pair and OOB data.

  * Fixed:

    * An issue where calling the :c:func:`pm_init` function two or more times would cause some of the internal asynchronous operation flags to have incorrect states.
    * The :c:func:`pm_address_resolve` function to return ``false`` instead of ``NRF_ERROR_INVALID_STATE`` when Peer Manager is not initialized.
    * An issue where the write buffer holding the bonding data before NVM writes was not released in all situations.
      The impact was minor, as new connections were able to reuse the already-allocated buffer(s).
    * An issue where the :c:func:`pm_allow_list_set` function wrote past the end of the internal allow list when given more peers than :c:macro:`BLE_GAP_WHITELIST_ADDR_MAX_COUNT`.
      The function now returns ``NRF_ERROR_DATA_SIZE``, as documented.
    * An issue where the GATT server cache was restored from a stack buffer after it went out of scope, which could corrupt the system attributes applied for a bonded peer.
    * An issue where the peer ID of an existing bond was associated with the connection even when re-pairing was not allowed.

* :ref:`lib_ble_queued_writes` library:

  * Fixed:

    * An issue where the :c:func:`ble_qwr_value_get` function could write beyond the supplied output buffer.
    * An issue where prepare writes to more attributes than the library can track could write beyond the internal list of written handles.

* :ref:`lib_bm_scheduler` library:

  * Fixed an issue where the data copy was attempted when an event was deferred without data.

* Zephyr queue (``zephyr_queue``) library:

  * Added interrupt locking around list operations to prevent a race condition where the list head could be permanently lost.

  * Updated the ``k_queue_get()`` function to assert and return ``NULL`` when called with a timeout other than ``K_NO_WAIT``, as blocking calls are not supported.

Bluetooth LE Services
---------------------

* Added the :ref:`lib_ble_service_mds` service for exporting Memfault diagnostic chunks over Bluetooth LE.

* :ref:`lib_ble_service_dis`:

  * Added support for configuring the Device Information Service characteristics at run time through the new :c:struct:`ble_dis_values` structure, passed using the ``values`` field of the :c:struct:`ble_dis_config` structure.
    When ``values`` is ``NULL``, the service is built from the Kconfig defaults as before.

* :ref:`lib_ble_service_mcumgr`:

  * Fixed:

    * An issue where a DFU over Bluetooth LE could stall when using small ATT MTU or data length values.
      The SMP response is split into many notifications, which could fill the SoftDevice notification (HVN) TX queue and cause the :c:func:`sd_ble_gatts_hvx` function to return :c:macro:`NRF_ERROR_RESOURCES`, dropping the remaining data.
      Notifications that fail with :c:macro:`NRF_ERROR_RESOURCES` are now retransmitted on the :c:macro:`BLE_GATTS_EVT_HVN_TX_COMPLETE` event once the SoftDevice frees queue space.
    * An issue where a negative errno return value from the :c:func:`smp_reassembly_collect` function was compared against a positive nRF error.
    * An issue where the content of an SMP reassembly buffer was not dropped when disconnecting from the Bluetooth peer during upload of a firmware image.
      This resulted in a timeout on the `nRF Connect Device Manager`_ mobile application side when trying to resume the upload after a disconnect.
    * An issue where an MCUmgr SMP response notification was always sent to the most recently connected peer when multiple peers were connected.
      Responses are now sent to the peer that sent the request.

* :ref:`lib_ble_service_hrs`:

  * Fixed an issue where the service would wrongly override its connection handle when the device connected to or disconnected from a different device.
    The service now ignores connections where the device has the central role, and only clears the connection handle when its own connection is terminated.

* :ref:`lib_ble_service_hrs_client`:

  * Added the :c:enumerator:`BLE_HRS_CLIENT_EVT_BSL_UPDATE` event to the :c:enum:`ble_hrs_client_evt_type` enumeration.

* :ref:`lib_ble_service_cgms`:

  * Fixed an issue where writes to the Session Start Time characteristic with an invalid length got a success reply.
    The service now replies with the ``BLE_GATT_STATUS_ATTERR_INVALID_ATT_VAL_LENGTH`` status, so the central knows that the value was not updated.

Samples
=======

* Updated the samples to use the :kconfig:option:`CONFIG_PSA_CRYPTO` Kconfig option to enable cryptography instead of the :kconfig:option:`CONFIG_NRF_SECURITY` Kconfig option.

Bluetooth LE samples
--------------------

* Added the :ref:`ble_mds_sample` sample.

* Updated:

  * All samples that use the :ref:`lib_peer_manager` library to:

    * Use a minimum encryption key size of 16 bytes in their default security parameters.
    * Enable LE Secure Connections (LESC).
    * Request Man-In-The-Middle (MITM) protection.

  * The following samples and applications to call the :c:func:`sd_ble_gatts_sys_attr_set` function only in response to the :c:macro:`BLE_GATTS_EVT_SYS_ATTR_MISSING` event:

    * :ref:`ug_dfu_firmware_loader` (Bluetooth LE)
    * :ref:`ble_lbs_sample`
    * :ref:`ble_nus_sample`
    * :ref:`ble_mcuboot_recovery_entry_sample`

* Removed:

  * The authentication status logging from the following samples and applications:

    * :ref:`ug_dfu_firmware_loader` (Bluetooth LE)
    * :ref:`ble_lbs_sample`
    * :ref:`ble_nus_sample`
    * :ref:`ble_pwr_profiling_sample`
    * :ref:`ble_mcuboot_recovery_entry_sample`

  * The handling of the unused :c:enumerator:`BLE_ADV_EVT_PEER_ADDR_REQUEST` event from the following samples:

    * :ref:`ble_bms_sample`
    * :ref:`ble_cgms_sample`
    * :ref:`ble_hids_keyboard_sample`
    * :ref:`ble_hids_mouse_sample`

* :ref:`ble_cgms_sample` sample:

  * Removed the call to the :c:func:`sd_ble_gatts_sys_attr_set` function from the main source file.
    The :ref:`lib_peer_manager` library takes care of calling this function when it is used.

* :ref:`ble_hrs_sample` sample:

  * Fixed the button configuration structure by making it static, so it does not go out of scope when returning from the button initialization function.
  * Removed redundant logging of authentication status from the main source file.
    Authentication status is logged by the :ref:`lib_peer_manager` library.

* :ref:`ble_hrs_central_sample` sample:

  * Updated the scanning to use the :c:macro:`BLE_SCAN_SCAN_PARAMS_DEFAULT` default for the scan parameters.
    This fixes an issue where microseconds were incorrectly used instead of 0.625-millisecond units.
    As a result, the scan interval and scan window are now shorter.

  * Fixed:

    * The disconnect button handler to only disconnect on button press, and not on button release.
    * The allow list disabling button to only trigger on button press, and not on button release.
    * An issue with the endianness of the target peripheral address when displaying the address on a :c:enumerator:`BLE_SCAN_EVT_CONNECTED` event and when supplying the scan filter address with the :kconfig:option:`CONFIG_SAMPLE_TARGET_PERIPHERAL_ADDR` Kconfig option.

* :ref:`ble_nus_sample` sample:

  * Fixed a bug with the UARTE RX buffer address provided with index 1.

* :ref:`ble_nus_central_sample` sample:

  * Updated:

    * To use **Button 1** to disconnect from the target peripheral to align with other central samples.
    * The scanning to use the :c:macro:`BLE_SCAN_SCAN_PARAMS_DEFAULT` default for the scan parameters.
      This fixes an issue where microseconds were incorrectly used instead of 0.625-millisecond units.
      As a result, the scan interval and scan window are now shorter.

  * Fixed:

    * The disconnect button handler to only disconnect on button press, and not on button release.
    * A bug with the UARTE RX buffer address provided with index 1.
    * An issue where the :kconfig:option:`CONFIG_SAMPLE_USE_TARGET_PERIPHERAL_ADDR` Kconfig option had no effect because the address scan filter was never added.
      The address of the connected peer is now also logged in the correct byte order.

* :ref:`peripheral_nfc_pairing_sample` sample:

  * Updated:

    * To reject pairing requests that do not use LE Secure Connections with OOB data.
    * To write new OOB data to the NFC tag after each pairing attempt, and to reject pairing if the OOB data is out of date.
    * To let the :ref:`lib_peer_manager` library handle the generation of the ECC key pair and OOB data.
    * To use the new :c:enumerator:`PM_EVT_LESC_ECC_KEYPAIR_RENEWED` Peer Manager event for updating the NFC OOB data when the ECC key pair is updated.
    * To use **Button 2** to start advertising.
    * To restrict connections to bonded peers only.
      Advertising now uses allow list, so new devices must first pair using OOB data exchanged over NFC.
      After bonding, they can reconnect without NFC.

Peripheral samples
------------------

* Added:

  * The :ref:`radio_test` sample.
  * The :ref:`spi_mngr_sample` sample, demonstrating read, page program, and sector erase on the on-board external NOR flash using the :ref:`lib_bm_spi_mngr` library.
  * The :ref:`bm_spi_sample` sample.

Soft peripheral samples
-----------------------

* Added the :ref:`sQSPI_sample` sample.

Known issues and limitations
============================

* MCUboot downgrade prevention is not supported in |BMshort|.
  See :ref:`ug_dfu` and :ref:`bm_software_maturity` for details.

Documentation
=============

* Added:

  * The :ref:`memfault_bm` page, which documents the Memfault integration on bare metal, including platform locking, the rules for calling Memfault APIs from ISR and main loop context, and the Memfault cloud prerequisites.
  * The :ref:`lib_ble_service_mds` library page.
  * The :ref:`ble_mds_sample` page, which includes the steps for getting started with Memfault.
  * The :ref:`api_ble_mds` API reference.
  * Security sections to the documentation of the Bluetooth LE samples that use the :ref:`lib_peer_manager` library, describing the configured security parameters.

* Updated:

  * The memory layout diagram generation script to parse RRAM and SRAM sizes directly from devicetree instead of hardcoded per-SoC values.
  * The :ref:`lib_nrf_sdh` page with expanded configuration, usage, and logging and diagnostics sections.
  * The device software maturity in :ref:`bm_software_maturity` for the nRF54LS05A, nRF54LS05B, and nRF54LV10A SoCs from Experimental to Supported.
    The nRF54LC10A SoC remains Experimental.
