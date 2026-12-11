import asyncio
import codecs
from bleak import BleakClient, BleakScanner

class HM10BleakClient:
    def __init__(self, target_name=None, target_address=None):
        self.target_name = target_name
        self.address = target_address
        self.client = None
        self.CHAR_UUID = "0000ffe1-0000-1000-8000-00805f9b34fb"
        self._rx_buffer = ""
        # Set whenever a notification arrives, so read()/read_until() can wait for it
        self._rx_event = asyncio.Event()
        # A multi-byte character may be split across two BLE packets
        self._decoder = codecs.getincrementaldecoder('utf-8')(errors='ignore')
        # The usable payload per packet for HM-10/CC2541
        self.MTU_PAYLOAD = 20 

    async def connect(self):
        def device_filter(device, adv):
            name_match = (self.target_name is None) or (device.name == self.target_name)
            addr_match = (self.address is None) or (device.address.upper() == self.address.upper())
            return name_match and addr_match

        print(f"Scanning for {self.target_name or 'device'}...")
        device = await BleakScanner.find_device_by_filter(device_filter, timeout=10.0)

        if not device:
            print("❌ Device not found.")
            return False
        
        self.client = BleakClient(device)
        await self.client.connect()
        await self.client.start_notify(self.CHAR_UUID, self._notification_handler)
        print(f"✅ Connected to {device.name}")
        return self.client.is_connected

    def _notification_handler(self, sender, data):
        self._rx_buffer += self._decoder.decode(bytes(data))
        self._rx_event.set()

    async def _wait_until(self, ready, timeout):
        """Waits until ready() is true. timeout: seconds; -1 waits with no limit.
        Returns False if the time ran out first."""
        loop = asyncio.get_running_loop()
        deadline = None if timeout is None or timeout < 0 else loop.time() + timeout
        while not ready():
            self._rx_event.clear()
            remaining = None if deadline is None else deadline - loop.time()
            if remaining is not None and remaining <= 0:
                return False
            try:
                await asyncio.wait_for(self._rx_event.wait(), remaining)
            except asyncio.TimeoutError:
                return ready()
        return True

    async def read(self, size=-1, timeout=0):
        """Returns text received from the HM-10.

        size: maximum number of characters to return; -1 returns everything received.
        timeout: seconds to wait for the first character. 0 returns at once,
                 -1 waits until something arrives.
        Returns "" if nothing arrived in time.
        """
        if not await self._wait_until(lambda: self._rx_buffer, timeout):
            return ""
        if size is None or size < 0:
            size = len(self._rx_buffer)
        out, self._rx_buffer = self._rx_buffer[:size], self._rx_buffer[size:]
        return out

    async def read_until(self, terminator='\n', timeout=-1):
        """Returns the text received before the next `terminator`, without the
        terminator, like Arduino's readStringUntil().

        terminator: the text that ends a message, '\n' by default.
        timeout: seconds to wait for the terminator; -1 waits until it arrives.
        Returns "" on timeout. Text without a terminator yet stays buffered.
        """
        if not terminator:
            raise ValueError("terminator must not be empty")
        if not await self._wait_until(lambda: terminator in self._rx_buffer, timeout):
            return ""
        end = self._rx_buffer.index(terminator)
        out, self._rx_buffer = self._rx_buffer[:end], self._rx_buffer[end + len(terminator):]
        return out

    async def write(self, data):
        """Sends text (str) or bytes in 20-byte chunks to respect BLE MTU constraints.
        Returns the number of bytes sent, 0 if the link is down."""
        if not self.client or not self.client.is_connected:
            return 0

        data = data.encode('utf-8') if isinstance(data, str) else bytes(data)
        
        # Slicing the data into MTU-sized chunks
        for i in range(0, len(data), self.MTU_PAYLOAD):
            chunk = data[i:i + self.MTU_PAYLOAD]
            await self.client.write_gatt_char(
                self.CHAR_UUID, 
                chunk, 
                response=False 
            )
            # Short delay to allow the HM-10/Arduino to process the UART buffer
            # Without this, the HM-10 might drop packets during high-speed UART transfer
            await asyncio.sleep(0.02)
        return len(data)

    async def disconnect(self):
        if self.client:
            await self.client.disconnect()
            print("\nDisconnected.")