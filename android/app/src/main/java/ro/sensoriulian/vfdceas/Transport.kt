package ro.sensoriulian.vfdceas

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothProfile
import android.content.Context
import android.net.Uri
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import org.json.JSONObject
import java.net.HttpURLConnection
import java.net.URL
import java.util.UUID

/** Canal de comunicare cu ceasul: Bluetooth LE sau Wi-Fi (HTTP). Ambele folosesc același JSON. */
interface Transport {
    val label: String
    val status: StateFlow<JSONObject?>
    val connected: StateFlow<Boolean>
    suspend fun connect(): Boolean
    suspend fun send(cmd: JSONObject)
    fun close()
}

object VfdUuids {
    val SERVICE: UUID = UUID.fromString("6e7a0001-5c2d-4f3a-9b6e-56464443ea01")
    val CMD: UUID = UUID.fromString("6e7a0002-5c2d-4f3a-9b6e-56464443ea01")
    val STATUS: UUID = UUID.fromString("6e7a0003-5c2d-4f3a-9b6e-56464443ea01")
    val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
}

// ------------------------------------------------------------------ Wi-Fi / HTTP

class HttpTransport(private val host: String, private val scope: CoroutineScope) : Transport {
    override val label = "Wi-Fi: $host"
    private val _status = MutableStateFlow<JSONObject?>(null)
    override val status = _status.asStateFlow()
    private val _connected = MutableStateFlow(false)
    override val connected = _connected.asStateFlow()
    private var poll: Job? = null

    private suspend fun post(body: String): JSONObject = withContext(Dispatchers.IO) {
        val c = URL("http://$host/api").openConnection() as HttpURLConnection
        try {
            c.connectTimeout = 4000
            c.readTimeout = 6000
            c.requestMethod = "POST"
            c.doOutput = true
            c.setRequestProperty("Content-Type", "application/json")
            c.outputStream.use { it.write(body.toByteArray()) }
            JSONObject(c.inputStream.bufferedReader().readText())
        } finally {
            c.disconnect()
        }
    }

    override suspend fun connect(): Boolean = try {
        _status.value = post("""{"cmd":"get"}""")
        _connected.value = true
        poll = scope.launch {
            var fails = 0
            while (isActive) {
                delay(2000)
                try {
                    _status.value = post("""{"cmd":"get"}""")
                    fails = 0
                    _connected.value = true
                } catch (e: Exception) {
                    if (++fails >= 3) _connected.value = false
                }
            }
        }
        true
    } catch (e: Exception) {
        false
    }

    override suspend fun send(cmd: JSONObject) {
        try {
            _status.value = post(cmd.toString())
        } catch (_: Exception) {
        }
    }

    override fun close() {
        poll?.cancel()
        _connected.value = false
    }
}

// ------------------------------------------------------------------ Bluetooth LE

@SuppressLint("MissingPermission")
@Suppress("DEPRECATION")
class BleTransport(private val ctx: Context, private val device: BluetoothDevice) : Transport {
    override val label = "Bluetooth: ${device.name ?: device.address}"
    private val _status = MutableStateFlow<JSONObject?>(null)
    override val status = _status.asStateFlow()
    private val _connected = MutableStateFlow(false)
    override val connected = _connected.asStateFlow()

    private var gatt: BluetoothGatt? = null
    private var cmdChar: BluetoothGattCharacteristic? = null
    private val ready = CompletableDeferred<Boolean>()
    private val writeMutex = Mutex()
    @Volatile private var writeDone: CompletableDeferred<Boolean>? = null

    private fun parse(bytes: ByteArray?) {
        if (bytes == null || bytes.isEmpty()) return
        try {
            _status.value = JSONObject(String(bytes))
        } catch (_: Exception) {
            // notificare trunchiată (MTU mic) — o ignorăm
        }
    }

    private fun markReady() {
        _connected.value = true
        if (!ready.isCompleted) ready.complete(true)
    }

    private val callback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                if (!g.requestMtu(517)) g.discoverServices()
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                _connected.value = false
                if (!ready.isCompleted) ready.complete(false)
                writeDone?.complete(false)
                g.close()
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            g.discoverServices()
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            val svc = g.getService(VfdUuids.SERVICE)
            if (svc == null) {
                ready.complete(false)
                return
            }
            cmdChar = svc.getCharacteristic(VfdUuids.CMD)
            val st = svc.getCharacteristic(VfdUuids.STATUS)
            if (st == null) {
                markReady()
                return
            }
            g.setCharacteristicNotification(st, true)
            val d = st.getDescriptor(VfdUuids.CCCD)
            if (d != null) {
                d.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                if (!g.writeDescriptor(d)) markReady()
            } else {
                markReady()
            }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            markReady()
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            parse(c.value)
        }

        override fun onCharacteristicRead(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            parse(c.value)
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            writeDone?.complete(status == BluetoothGatt.GATT_SUCCESS)
        }
    }

    override suspend fun connect(): Boolean {
        gatt = device.connectGatt(ctx, false, callback, BluetoothDevice.TRANSPORT_LE)
        val ok = withTimeoutOrNull(15000) { ready.await() } ?: false
        if (ok) send(JSONObject().put("cmd", "get")) else close()
        return ok
    }

    override suspend fun send(cmd: JSONObject) {
        writeMutex.withLock {
            val g = gatt ?: return
            val c = cmdChar ?: return
            val done = CompletableDeferred<Boolean>()
            writeDone = done
            c.writeType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
            c.value = cmd.toString().toByteArray()
            if (!g.writeCharacteristic(c)) return
            withTimeoutOrNull(5000) { done.await() }
        }
    }

    override fun close() {
        try {
            gatt?.disconnect()
            gatt?.close()
        } catch (_: Exception) {
        }
        gatt = null
        _connected.value = false
    }
}

// ------------------------------------------------------------------ OTA prin Wi-Fi

/** Trimite fișierul .bin la http://host/update (multipart). Întoarce mesajul de rezultat. */
suspend fun uploadOta(ctx: Context, host: String, uri: Uri, progress: (Float) -> Unit): String =
    withContext(Dispatchers.IO) {
        val boundary = "----vfdceas" + System.currentTimeMillis()
        val size = ctx.contentResolver.openFileDescriptor(uri, "r")?.use { it.statSize } ?: -1L
        val head = ("--$boundary\r\n" +
                "Content-Disposition: form-data; name=\"firmware\"; filename=\"firmware.bin\"\r\n" +
                "Content-Type: application/octet-stream\r\n\r\n").toByteArray()
        val tail = "\r\n--$boundary--\r\n".toByteArray()

        val c = URL("http://$host/update").openConnection() as HttpURLConnection
        try {
            c.connectTimeout = 5000
            c.readTimeout = 90000
            c.requestMethod = "POST"
            c.doOutput = true
            c.setRequestProperty("Content-Type", "multipart/form-data; boundary=$boundary")
            if (size > 0) c.setFixedLengthStreamingMode(head.size + size + tail.size)
            else c.setChunkedStreamingMode(4096)

            c.outputStream.use { os ->
                os.write(head)
                val ins = ctx.contentResolver.openInputStream(uri) ?: error("Nu pot citi fișierul")
                ins.use {
                    val buf = ByteArray(4096)
                    var sent = 0L
                    while (true) {
                        val n = it.read(buf)
                        if (n < 0) break
                        os.write(buf, 0, n)
                        sent += n
                        if (size > 0) progress(sent.toFloat() / size)
                    }
                }
                os.write(tail)
            }
            val code = c.responseCode
            val body = (if (code < 400) c.inputStream else c.errorStream)
                ?.bufferedReader()?.readText().orEmpty()
            if (code in 200..299) "Firmware încărcat. Ceasul repornește. ($body)"
            else "Eroare $code: $body"
        } catch (e: Exception) {
            // ceasul poate reporni înainte să trimită răspunsul complet
            if (size > 0) "Trimis. Dacă ceasul a repornit, actualizarea a reușit. (${e.message})"
            else "Eroare: ${e.message}"
        } finally {
            c.disconnect()
        }
    }
