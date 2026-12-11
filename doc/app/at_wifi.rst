.. _SM_AT_WIFI:

Wi-Fi AT commands
*****************

.. contents::
   :local:
   :depth: 1

The Wi-Fi scan command is available on the nRF9251 when ``CONFIG_SM_WIFI_SCAN`` and ``CONFIG_SM_AT_WIFI`` are enabled.
The modem must support Wi-Fi scanning and have it enabled in its functional mode.
The command does not change the functional mode.

Scan for Wi-Fi access points #XWIFISCAN
=======================================

The ``#XWIFISCAN`` command starts a scan for 2.4 GHz Wi-Fi access points.
Only one scan can be active at a time, including scans requested by other Serial Modem features.

Set command
-----------

Syntax
~~~~~~

::

   AT#XWIFISCAN=1[,<channels>[,<dwell_ms>[,<actions>[,<max_aps>]]]]

The parameters are decimal integers.
Optional parameters can only be omitted from the end of the command.

<channels>
   Channel bitmap, where bit 0 selects channel 1 and bit 13 selects channel 14.
   The value range is ``1`` to ``16383``.
   The special value ``65535`` selects all channels and is the default.

<dwell_ms>
   Desired scan time per channel in milliseconds.
   Use ``0`` for the modem default of 1000 ms, or a value from ``100`` to ``65535``.
   The modem may shorten the scan time.

<actions>
   Scan action bitmap, with a default of ``0``.

   * Bit 0 (``1``): Ignore probe responses and scan only beacons.
   * Bit 1 (``2``): Ignore locally administered MAC addresses.
   * Bit 2 (``4``): Increase maximum receiver gain.
   * Bit 3 (``8``): Enable offline processing.

<max_aps>
   Maximum number of access points requested from the modem and stored.
   The value range is ``1`` to ``20`` and the default is ``20``.
   Reaching this limit does not necessarily mean that the scan found all available access points.

The final ``OK`` response means the scan was accepted, not that it completed.
An immediate failure returns ``ERROR`` and does not produce scan notifications.

Unsolicited notifications
~~~~~~~~~~~~~~~~~~~~~~~~~

The command reports each stored access point after the scan completes:

::

   #XWIFIAP: "<mac>",<rssi>,<channel>,"<ssid_hex>"

``<mac>`` is the access point MAC address.
``<rssi>`` is the signal strength in dBm, or ``0`` if not measured.
``<channel>`` is the Wi-Fi channel number.
``<ssid_hex>`` is the hexadecimal encoding of the null-terminated SSID provided by the modem, excluding its terminator.
An empty SSID is reported as an empty string.
The modem API does not provide an SSID length, so bytes after an embedded null cannot be reported.

The final notification has the following format:

::

   #XWIFISCAN: <status>,<count>,<truncated>

``<status>`` is ``0`` on success, a positive modem scan status on failure, or a negative error code if the modem library shuts down. Modem statuses are ``2`` for aborted, ``3`` for timeout, ``4`` for scan failure, and ``6`` for insufficient modem memory.
Partial results may precede a failure status.
``<count>`` is the number of access points stored.
``<truncated>`` is ``1`` if a result received from the modem did not fit in the Serial Modem buffer, and ``0`` otherwise.
The modem's own result limit is not reported as buffer truncation.

Notifications are routed to the pipe that started the scan.
They can be lost if the pipe closes or if the AT host cannot allocate a notification.

Example
~~~~~~~

::

   AT#XWIFISCAN=1
   OK
   #XWIFIAP: "aa:bb:cc:dd:ee:ff",-62,6,"43616665"
   #XWIFISCAN: 0,1,0

Read command
------------

The read command is not supported.

Test command
------------

The test command reports the operation and maximum supported access point count.
