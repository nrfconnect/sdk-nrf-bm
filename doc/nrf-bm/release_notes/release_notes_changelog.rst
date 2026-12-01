.. _nrf_bm_release_notes_2099:

Changelog for |BMlong| v2.0.99
##############################

This changelog reflects the most relevant changes from the latest official release.

Changelog
*********

The following sections provide detailed lists of changes by component.

SDK installation
================

No changes since the latest nRF Connect SDK Bare Metal release.

S115 SoftDevice
===============

* Updated the SoftDevice to v11.0.0.
  See the :ref:`SoftDevice release notes <softdevice_docs>` for details.
  Note that the ``components/softdevice/nrf54lv`` folder was renamed to ``components/softdevice/nrf54lv_nrf54lc``.

S145 SoftDevice
===============

* Updated the SoftDevice to v11.0.0.
  See the :ref:`SoftDevice release notes <softdevice_docs>` for details.
  Note that the ``components/softdevice/nrf54lv`` folder was renamed to ``components/softdevice/nrf54lv_nrf54lc``.

SoftDevice Handler
==================

* Fixed:

  * An issue where using the :kconfig:option:`CONFIG_NRF_SDH_LOG_SD_INFO` Kconfig option for MCUboot board targets would log invalid SoftDevice version data.
    The logging now takes the SoftDevice partition offset into account for those board targets.
  * An issue where the SoftDevice handler did not clear its in-progress state after a failed enable or disable operation.
    Subsequent enable or disable requests then incorrectly returned ``-EINPROGRESS``.

Boards
======

Added:

* Support for the nRF54LS05A SoC, emulated on the nRF54LS05 DK through the ``bm_nrf54ls05dk/nrf54ls05a/cpuapp/*`` board targets.
* Support for the nRF54LC10A SoC, running on the nRF54LC10 DK (PCA10226)
* ``BOARD_EXTERNAL_MEMORY_*`` macros to the :file:`board-config.h` file of the ``bm_nrf54l15dk`` and ``bm_nrf54lm20dk`` board targets  (SPIM instance, SCK/MOSI/MISO/CS, and WP#/RST# strap pins) for on-board SPI external flash.
  Other BM development kits do not have external flash memory on the board, so their :file:`board-config.h` files omit these macros.

* Updated:

  * All boards to use ``zephyr,mapped-partition`` instead of ``zephyr,fixed-partitions`` and ``zephyr,fixed-subpartitions``.
    When referencing partition nodes, the code now uses ``PARTITION_*`` macros instead of ``DT_*`` and ``FIXED_PARTITION_*`` macros.
    The use of the :kconfig:option:`CONFIG_FLASH_LOAD_OFFSET` Kconfig option is also replaced by ``PARTITION_*`` macros.
  * All boards to use specific J-Link devices from the nRF54L Series devices.
    This improves debugging in VS Code.
  * The number of required board qualifiers (reduced by one), as of changes in upstream Zephyr.
  * The emulated board targets to include erratas that were previously not used due to unexpected values in FICR.

* Removed:

  * The override for ``cpuapp_rram`` size for all boards as RRAM is no longer reserved for the RISC-V core by default.

Build and configuration system
==============================

* Updated:

  * The :file:`west.yml` file to add ``memfault-firmware-sdk`` to the |NCS| manifest allowlist.
  * The :file:`zephyr/module.yml` file to declare a build dependency on ``memfault-firmware-sdk``.

* Removed the internal nRF54L platform abstractions from the Nordic SoC integration.
  All references to the :kconfig:option:`CONFIG_NRF_PLATFORM_LUMOS` Kconfig option have been replaced with the :kconfig:option:`CONFIG_SOC_SERIES_NRF54L` Kconfig option.

Bootloader
==========

* Fixed an issue where the :kconfig:option:`SB_CONFIG_BM_BOOT_BOOTCONF_LOCK_WRITES` sysbuild Kconfig option could not be enabled on the nRF54LM20A and nRF54LS05B SoCs.

DFU
===

* Updated the installer application to prevent Out-Of-Bound reads and writes of the new firmware image.

* Fixed an issue where an interrupted image upload left the hash of the previous image in place.
  DFU clients then reported the previous image as already present and skipped the upload, leaving a broken image.
  The image management now erases the image tail when a new upload starts.

Interrupts
==========

No changes since the latest nRF Connect SDK Bare Metal release.

Logging
=======

No changes since the latest nRF Connect SDK Bare Metal release.

Drivers
=======

No changes since the latest nRF Connect SDK Bare Metal release.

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

  * :kconfig:option:`CONFIG_BM_MEMFAULT_LOCK` - ``irq_lock()``-based ``memfault_lock()`` / ``memfault_unlock()`` for builds without Zephyr multithreading (default when ``NCS_BM && MEMFAULT && !MULTITHREADING``).
    Enabling this option also excludes the ``k_mutex``-based ``memfault_platform_lock.c`` file of the Memfault SDK from the build, so that Memfault links without :kconfig:option:`CONFIG_MULTITHREADING`.

Soft peripherals
----------------

* Added the soft peripheral subsystem, enabled using the :kconfig:option:`CONFIG_BM_SOFTPERIPHERAL` Kconfig option, with support for the sQSPI, sCAN, and sEMMC soft peripherals.
  See :ref:`ug_bm_softperipheral` for details.

Libraries
=========

* Added the :ref:`lib_bm_spi_mngr` library for queued SPI controller transactions on a single SPIM instance.
  Enable it using the :kconfig:option:`CONFIG_BM_SPI_MNGR` Kconfig option.
  See :ref:`lib_bm_spi_mngr` for an overview and :ref:`SPI transaction manager API reference <api_bm_spi_mngr>` for the full API.

* :ref:`lib_ble_conn_params`:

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

* :ref:`lib_ble_adv` library:

  * Added the :c:func:`ble_adv_data_manufacturer_data_find` function to locate manufacturer-specific data in an advertising payload and prefix-match it against a target value.

* :ref:`lib_ble_scan` library:

  * Added:

    * Support for filtering by manufacturer-specific data using the :c:macro:`BLE_SCAN_MANUFACTURER_DATA_FILTER` filter type.
    * The :kconfig:option:`CONFIG_BLE_SCAN_MANUFACTURER_DATA_COUNT` and :kconfig:option:`CONFIG_BLE_SCAN_MANUFACTURER_DATA_MAX_LEN` Kconfig options to configure the manufacturer data filter capacity and maximum payload length.

  * Fixed:

    * Replaced the use of the :c:func:`strlen` and :c:func:`strcmp` functions with the :c:func:`strnlen` and :c:func:`strncmp` functions respectively, to avoid out-of-bounds reads and false matches.

* :ref:`lib_peer_manager` library:

  * Added:

    * The :c:enumerator:`PM_EVT_LESC_ECC_KEYPAIR_RENEWED` event, which notifies the application that the ECC key pair and the OOB data has changed.
    * The :c:func:`nrf_ble_lesc_keypair_renew_request` function for requesting that the ECC key pair should be renewed from the :c:func:`nrf_ble_lesc_request_handler` function.

  * Updated:

    * The :c:func:`pm_init` function to clear the list of event handlers registered with the :c:func:`pm_register` function.
    * The :c:func:`pm_init` function to clear the default security parameters set with the :c:func:`pm_sec_params_set` function.
    * The :c:func:`pm_register` function to return ``NRF_ERROR_NULL`` when the event handler parameter is ``NULL``.
      The check was documented but was missing.
    * The LESC key agreement handling to clear the static RAM copy of the ECDH shared secret after the secret have been handed over to the SoftDevice using the :c:func:`sd_ble_gap_lesc_dhkey_reply` function.
    * The :kconfig:option:`CONFIG_PM_LESC_GENERATE_NEW_KEYS` Kconfig option to be enabled by default.
      This option forces the use of new ECC key pair for each pairing procedure.
    * The :file:`peer_manager_handler.c` file with missing logging and asserts where the ``APP_ERROR_CHECK`` macro was used in nRF5 SDK.
    * The sources of the :c:enumerator:`PM_EVT_CONN_SEC_CONFIG_REQ` event to fill the peer ID field.
      Use the value of the peer ID field instead of calling the :c:func:`pm_peer_id_get` function when handling this event.
    * The write buffer release function in the peer database submodule to erase the contents of the write buffer record on release.
    * The LESC module to renew the ECC key pair from the :c:func:`nrf_ble_lesc_request_handler` function to avoid calling PSA API functions from ISR.
      Following this change, the registered :c:func:`nrf_ble_lesc_peer_oob_data_handler` handler function is no longer called from ISR and is instead called as part of the :c:func:`nrf_ble_lesc_request_handler` function.

  * Deprecated the :c:func:`nrf_ble_lesc_keypair_generate` and the :c:func:`nrf_ble_lesc_own_oob_data_generate` functions.
    Use the :c:func:`nrf_ble_lesc_keypair_renew_request` function and the :c:enumerator:`PM_EVT_LESC_ECC_KEYPAIR_RENEWED` event instead when you need to regenerate the ECC key pair and OOB data.

  * Fixed:

    * An issue where calling the :c:func:`pm_init` function two or more times would cause some of the internal asynchronous operation flags to have incorrect states.
    * The :c:func:`pm_address_resolve` function to return ``false`` instead of ``NRF_ERROR_INVALID_STATE`` when Peer Manager is not initialized.
    * An issue where the write buffer holding the bonding data before NVM writes was not released in all situations.
      The impact was minor, as new connections were able to reuse the already-allocated buffer(s).
    * An issue where the :c:func:`pm_allow_list_set` function wrote past the end of the internal allow list when given more peers than :c:macro:`BLE_GAP_WHITELIST_ADDR_MAX_COUNT`.
      The function now returns ``NRF_ERROR_DATA_SIZE``, as documented.

* :ref:`lib_ble_queued_writes` library:

  * Fixed:

    * An issue where the :c:func:`ble_qwr_value_get` could write beyond the supplied output buffer.

* ``Zephyr queue`` library:

  * Added interrupt locking around list operations to prevent a race condition where the list head could be permanently lost.

  * Updated to return ``NULL`` on blocking calls to the :c:func:`z_impl_k_queue_get` function.

Bluetooth LE Services
---------------------

* Added the :ref:`lib_ble_service_mds` service for exporting Memfault diagnostic chunks over Bluetooth LE.

* :ref:`lib_ble_scan`:

  * Updated:

    * The :c:member:`ble_scan_filter_data.addr_filter.addr` and :c:member:`ble_scan_filter_data.name_filter.name` to be ``const`` in the :c:struct:`ble_scan_filter_data` structure.
    * The connection parameter Kconfig defaults to align with the Kconfig defaults in the :ref:`lib_ble_conn_params` library.
    * The :c:macro:`BLE_SCAN_CONN_PARAMS_DEFAULT` macro to use the :kconfig:option:`CONFIG_BLE_SCAN_SUPERVISION_TIMEOUT` Kconfig option for the supervision timeout.

* :ref:`lib_ble_service_dis`:

  * Added support for configuring the Device Information Service characteristics at run time through the new :c:struct:`ble_dis_values` structure, passed using the ``values`` field of :c:struct:`ble_dis_config`.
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

  * Fixed an issue where the :c:func:`on_connect` and :c:func:`on_disconnect` functions would wrongly override the connection handle upon connecting to a different device.

* :ref:`lib_ble_service_hrs_client`:

  * Added the :c:enumerator:`BLE_HRS_CLIENT_EVT_BSL_UPDATE` event to the :c:enum:`ble_hrs_client_evt_type` enum.

* :ref:`lib_ble_service_cgms`:

  * Fixed an issue where writes to the Session Start Time characteristic with an invalid length got a success reply.
    The service now replies with the ``BLE_GATT_STATUS_ATTERR_INVALID_ATT_VAL_LENGTH`` status, so the central knows that the value was not updated.

Libraries for NFC
-----------------

No changes since the latest nRF Connect SDK Bare Metal release.

Utils
-----

No changes since the latest nRF Connect SDK Bare Metal release.

Samples
=======

* The :kconfig:option:`CONFIG_PSA_CRYPTO` Kconfig option is now used to enable cryptography instead of the :kconfig:option:`CONFIG_NRF_SECURITY` Kconfig option.

Peripheral samples
------------------

* Added:

  * The :ref:`radio_test` sample.
  * The :ref:`spi_mngr_sample` sample, demonstrating read, page program, and sector erase on the on-board external NOR flash using the :ref:`lib_bm_spi_mngr` library.
  * The :ref:`bm_spi_sample` sample.

Soft peripheral samples
-----------------------

* Added the :ref:`sQSPI_sample` sample.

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

  * The handling of the :c:enumerator:`BLE_ADV_EVT_PEER_ADDR_REQUEST` event, that was not used, from the following samples:

    * :ref:`ble_bms_sample`
    * :ref:`ble_cgms_sample`
    * :ref:`ble_hids_keyboard_sample`
    * :ref:`ble_hids_mouse_sample`

* :ref:`ble_cgms_sample` sample:

  * Removed the call to the :c:func:`sd_ble_gatts_sys_attr_set` function from the main source file.
    The :ref:`lib_peer_manager` library takes care of calling this function when :ref:`lib_peer_manager` is used.

* :ref:`ble_hrs_sample` sample:

  * Fixed the button configuration structure to static so it does not go out of scope when returning from the button initialization function.
  * Removed redundant logging of authentication status from the main source file.
    Authentication status is logged by :ref:`lib_peer_manager` library.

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

* :ref:`peripheral_nfc_pairing_sample` sample:

  * Updated:

    * To reject pairing requests that do not use LE Secure Connections with OOB data.
    * To write new OOB data to the NFC tag after each pairing attempt, and to reject pairing if the OOB data is out of date.
    * To let the :ref:`lib_peer_manager` library handle the generation of the ECC key pair and OOB data.
    * To use the new :c:enumerator:`PM_EVT_LESC_ECC_KEYPAIR_RENEWED` peer manager event for updating the NFC OOB data when the ECC key pair is updated.
    * To use **Button 2** to start advertising.
    * To restrict connections to bonded peers only.
      Advertising now uses allow list, so new devices must first pair using OOB data exchanged over NFC.
      After bonding, they can reconnect without NFC.

NFC samples
-----------

No changes since the latest nRF Connect SDK Bare Metal release.

DFU samples
-----------

No changes since the latest nRF Connect SDK Bare Metal release.

Subsystem samples
-----------------

No changes since the latest nRF Connect SDK Bare Metal release.

Known issues and limitations
============================

No changes since the latest nRF Connect SDK Bare Metal release.

Documentation
=============

* Updated the memory layout diagram generation script to parse RRAM and SRAM sizes directly from devicetree instead of hardcoded per-SoC values.

* Added:

  * The :ref:`memfault_bm` page, which documents the Memfault integration on bare metal, including platform locking, the rules for calling Memfault APIs from ISR and main loop context, and the Memfault cloud prerequisites.
  * The :ref:`lib_ble_service_mds` library page.
  * The :ref:`ble_mds_sample` page, which includes the steps for getting started with Memfault.
  * The :ref:`api_ble_mds` API reference.
