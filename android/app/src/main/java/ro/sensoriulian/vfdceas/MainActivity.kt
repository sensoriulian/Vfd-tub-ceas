package ro.sensoriulian.vfdceas

import android.Manifest
import android.annotation.SuppressLint
import android.app.Application
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.ParcelUuid
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import androidx.lifecycle.viewmodel.compose.viewModel
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.launch
import org.json.JSONObject
import kotlin.math.roundToInt

private val Teal = Color(0xFF2DD4BF)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme(primary = Teal, secondary = Color(0xFF38BDF8))) {
                Surface(Modifier.fillMaxSize(), color = Color(0xFF0B1120)) { App() }
            }
        }
    }
}

// ================================================================== setările din formular

data class Form(
    val cs: Float = 10f, val ts: Float = 5f, val br: Float = 10f,
    val dt: Boolean = true, val on: Boolean = true, val st: Boolean = true,
    val to: String = "0.0",
    val nOn: Boolean = false, val nFr: String = "23", val nTo: String = "7", val nBr: Float = 0f,
    val ntp: Boolean = true, val tz: String = "EET-2EEST,M3.5.0/3,M10.5.0/4",
    val wifi: Boolean = true, val ble: Boolean = true,
    val fmt: Int = 1, val tf: Boolean = true,
) {
    fun toJson(): JSONObject = JSONObject()
        .put("cmd", "set")
        .put("cs", cs.roundToInt()).put("ts", ts.roundToInt()).put("br", br.roundToInt())
        .put("dt", dt).put("on", on).put("st", st)
        .put("to", to.replace(',', '.').toDoubleOrNull() ?: 0.0)
        .put("nOn", nOn).put("nFr", nFr.toIntOrNull() ?: 23).put("nTo", nTo.toIntOrNull() ?: 7)
        .put("nBr", nBr.roundToInt())
        .put("ntp", ntp).put("tz", tz).put("wifi", wifi).put("ble", ble)
        .put("fmt", fmt).put("tf", tf)

    companion object {
        fun from(c: JSONObject) = Form(
            cs = c.optInt("cs", 10).toFloat(), ts = c.optInt("ts", 5).toFloat(), br = c.optInt("br", 10).toFloat(),
            dt = c.optBoolean("dt", true), on = c.optBoolean("on", true), st = c.optBoolean("st", true),
            to = c.optDouble("to", 0.0).toString(),
            nOn = c.optBoolean("nOn"), nFr = c.optInt("nFr", 23).toString(), nTo = c.optInt("nTo", 7).toString(),
            nBr = c.optInt("nBr", 0).toFloat(),
            ntp = c.optBoolean("ntp", true), tz = c.optString("tz", "EET-2EEST,M3.5.0/3,M10.5.0/4"),
            wifi = c.optBoolean("wifi", true), ble = c.optBoolean("ble", true),
            fmt = c.optInt("fmt", 1), tf = c.optBoolean("tf", true),
        )
    }
}

// ================================================================== ViewModel

@SuppressLint("MissingPermission")
class VfdViewModel(app: Application) : AndroidViewModel(app) {
    var transport by mutableStateOf<Transport?>(null)
    var connecting by mutableStateOf(false)
    var message by mutableStateOf("")
    var scanning by mutableStateOf(false)
    val devices = mutableStateListOf<BluetoothDevice>()
    val otaProgress = MutableStateFlow(-1f)

    private val scanCb = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val uuids = result.scanRecord?.serviceUuids.orEmpty()
            val name = result.scanRecord?.deviceName ?: result.device.name
            val match = uuids.contains(ParcelUuid(VfdUuids.SERVICE)) || name?.startsWith("VFD") == true
            if (match && devices.none { it.address == result.device.address }) devices.add(result.device)
        }
    }

    fun startScan() {
        val adapter = getApplication<Application>().getSystemService(BluetoothManager::class.java)?.adapter
        val scanner = adapter?.bluetoothLeScanner
        if (adapter == null || !adapter.isEnabled || scanner == null) {
            message = "Pornește Bluetooth-ul telefonului."
            return
        }
        devices.clear()
        scanning = true
        message = ""
        scanner.startScan(null, ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), scanCb)
        viewModelScope.launch {
            delay(8000)
            try { scanner.stopScan(scanCb) } catch (_: Exception) {}
            scanning = false
            if (devices.isEmpty()) message = "Niciun ceas găsit. Verifică dacă Bluetooth-ul ceasului e pornit (BTN2)."
        }
    }

    fun connectBle(d: BluetoothDevice) = connectWith(BleTransport(getApplication(), d))
    fun connectWifi(host: String) = connectWith(HttpTransport(host.trim(), viewModelScope))

    private fun connectWith(t: Transport) {
        transport?.close()
        connecting = true
        message = ""
        viewModelScope.launch {
            if (t.connect()) transport = t else message = "Nu mă pot conecta (${t.label})."
            connecting = false
        }
    }

    fun disconnect() {
        transport?.close()
        transport = null
    }

    fun send(cmd: JSONObject, ok: String? = null) {
        val t = transport ?: return
        viewModelScope.launch {
            t.send(cmd)
            if (ok != null) message = ok
        }
    }

    fun syncTime() = send(
        JSONObject().put("cmd", "time").put("epoch", System.currentTimeMillis() / 1000),
        "Ora a fost trimisă."
    )

    fun ota(host: String, uri: Uri) {
        viewModelScope.launch {
            otaProgress.value = 0f
            message = "Se încarcă firmware-ul..."
            message = uploadOta(getApplication(), host, uri) { otaProgress.value = it }
            otaProgress.value = -1f
        }
    }

    override fun onCleared() {
        transport?.close()
    }
}

// ================================================================== UI

@Composable
fun App(vm: VfdViewModel = viewModel()) {
    val perms = remember {
        if (Build.VERSION.SDK_INT >= 31)
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
    }
    val permLauncher = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { res ->
        if (res.values.all { it }) vm.startScan() else vm.message = "Fără permisiunea Bluetooth nu pot căuta ceasul."
    }

    Column(
        Modifier
            .fillMaxSize()
            .safeDrawingPadding()
            .imePadding()
            .verticalScroll(rememberScrollState())
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        Text("VFD Ceas", color = Teal, fontSize = 24.sp, fontWeight = FontWeight.Bold)

        val t = vm.transport
        if (t == null) {
            ConnectCard(vm) { permLauncher.launch(perms) }
        } else {
            val status by t.status.collectAsState()
            val connected by t.connected.collectAsState()
            StatusCard(t.label, connected, status) { vm.disconnect() }
            status?.optJSONObject("cfg")?.let { cfg -> SettingsCard(vm, cfg, t) }
            TimeCard(vm)
            WifiCard(vm)
            OtaCard(vm, t, status)
        }

        if (vm.message.isNotEmpty()) {
            Text(vm.message, color = Color(0xFFFDE68A), fontSize = 14.sp)
        }
        Spacer(Modifier.height(30.dp))
    }
}

@Composable
fun Section(title: String, content: @Composable () -> Unit) {
    Card(
        colors = CardDefaults.cardColors(containerColor = Color(0xFF1E293B)),
        modifier = Modifier.fillMaxWidth()
    ) {
        Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(title, fontWeight = FontWeight.Bold, color = Color(0xFFE2E8F0))
            content()
        }
    }
}

@Composable
fun ConnectCard(vm: VfdViewModel, onScan: () -> Unit) {
    var host by remember { mutableStateOf("192.168.4.1") }
    Section("Conectare") {
        Text("Bluetooth", color = Teal)
        Button(onClick = onScan, enabled = !vm.scanning && !vm.connecting) {
            Text(if (vm.scanning) "Caut..." else "Caută ceasul pe Bluetooth")
        }
        vm.devices.forEach { d ->
            @SuppressLint("MissingPermission")
            val name = d.name ?: "VFD-Ceas"
            OutlinedButton(onClick = { vm.connectBle(d) }, enabled = !vm.connecting, modifier = Modifier.fillMaxWidth()) {
                Text("$name  (${d.address})")
            }
        }
        HorizontalDivider(Modifier.padding(vertical = 6.dp))
        Text("Wi-Fi", color = Teal)
        Text(
            "Mod punct de acces: conectează telefonul la rețeaua VFD-Ceas (parola vfdceas1) și folosește 192.168.4.1. " +
                    "Dacă ceasul e pe routerul tău, scrie IP-ul lui (îl vezi în aplicație când ești pe Bluetooth).",
            fontSize = 12.sp, color = Color(0xFF94A3B8)
        )
        OutlinedTextField(host, { host = it }, label = { Text("Adresă IP / vfd-ceas.local") }, singleLine = true,
            modifier = Modifier.fillMaxWidth())
        Button(onClick = { vm.connectWifi(host) }, enabled = !vm.connecting) {
            Text(if (vm.connecting) "Se conectează..." else "Conectează prin Wi-Fi")
        }
    }
}

@Composable
fun StatusCard(label: String, connected: Boolean, s: JSONObject?, onDisconnect: () -> Unit) {
    Section(label) {
        if (!connected) Text("Legătură pierdută...", color = Color(0xFFF87171))
        if (s != null) {
            Text(s.optString("time", "--"), color = Teal, fontSize = 26.sp, fontFamily = FontFamily.Monospace)
            val temp = if (s.has("t")) "%.1f °C".format(s.optDouble("t")) else "-- °C"
            val hum = if (s.has("h")) "%.1f %%".format(s.optDouble("h")) else "-- %"
            Text("$temp    $hum", fontSize = 18.sp, fontFamily = FontFamily.Monospace)
            Text(
                "Wi-Fi: ${s.optString("wifi")} ${s.optString("ip")}   BLE: ${if (s.optBoolean("ble")) "pornit" else "oprit"}\n" +
                        "RTC: ${if (s.optBoolean("rtc")) "OK" else "LIPSĂ"}   DHT22: ${if (s.optBoolean("dht")) "OK" else "LIPSĂ"}   " +
                        "NTP: ${if (s.optBoolean("ntp")) "da" else "nu"}   firmware v${s.optString("ver")}",
                fontSize = 12.sp, color = Color(0xFF94A3B8)
            )
        } else {
            Text("Aștept datele de la ceas...")
        }
        OutlinedButton(onClick = onDisconnect) { Text("Deconectează") }
    }
}

@Composable
fun SwitchRow(label: String, value: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(label, Modifier.weight(1f))
        Switch(value, onChange)
    }
}

@Composable
fun FormatOption(sample: String, desc: String, selected: Boolean, onClick: () -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        RadioButton(selected = selected, onClick = onClick)
        Column {
            Text(sample, fontFamily = FontFamily.Monospace)
            Text(desc, fontSize = 12.sp, color = Color(0xFF94A3B8))
        }
    }
}

fun previewText(f: Form): String {
    val t = if (f.fmt == 1) "22.46" else "22.46.30"
    val d = if (f.fmt == 1) "28.12.2026" else "28.12.26"
    return when {
        !f.dt -> t
        f.tf -> "$t  $d"
        else -> "$d  $t"
    }
}

@Composable
fun SliderRow(label: String, value: Float, range: ClosedFloatingPointRange<Float>, suffix: String, onChange: (Float) -> Unit) {
    val steps = (range.endInclusive - range.start).roundToInt() - 1
    Text("$label: ${value.roundToInt()}$suffix")
    Slider(value, onChange, valueRange = range, steps = steps.coerceAtLeast(0))
}

@Composable
fun SettingsCard(vm: VfdViewModel, cfg: JSONObject, t: Transport) {
    // formularul se încarcă o singură dată pe conexiune, apoi îl editează utilizatorul
    var form by remember(t) { mutableStateOf(Form.from(cfg)) }
    var loaded by remember(t) { mutableStateOf(false) }
    LaunchedEffect(cfg.toString()) {
        if (!loaded) { form = Form.from(cfg); loaded = true }
    }

    Section("Afișaj") {
        SliderRow("Ceas pe ecran", form.cs, 0f..60f, " s (0 = nu)") { form = form.copy(cs = it) }
        SliderRow("Temperatură pe ecran", form.ts, 0f..60f, " s (0 = nu)") { form = form.copy(ts = it) }
        SliderRow("Luminozitate", form.br, 1f..10f, "/10") { form = form.copy(br = it) }
        SwitchRow("Display pornit", form.on) { form = form.copy(on = it) }
        SwitchRow("Data pe pagina de ceas", form.dt) { form = form.copy(dt = it) }
        Text("Format ceas", color = Teal)
        FormatOption("22.46  28.12.2026", "fără secunde, anul întreg", form.fmt == 1) { form = form.copy(fmt = 1) }
        FormatOption("22.46.30  28.12.26", "cu secunde, anul pe 2 cifre", form.fmt == 0) { form = form.copy(fmt = 0) }
        SwitchRow("Ora înaintea datei", form.tf) { form = form.copy(tf = it) }
        Text("Pe ecran: " + previewText(form), fontFamily = FontFamily.Monospace, color = Teal, fontSize = 15.sp)
        SwitchRow("Simboluri stare (I / II / E)", form.st) { form = form.copy(st = it) }
        OutlinedTextField(form.to, { form = form.copy(to = it) }, label = { Text("Corecție temperatură °C") },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal), singleLine = true)
    }
    Section("Mod noapte") {
        SwitchRow("Activ", form.nOn) { form = form.copy(nOn = it) }
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            OutlinedTextField(form.nFr, { form = form.copy(nFr = it) }, label = { Text("De la ora") },
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number), singleLine = true,
                modifier = Modifier.weight(1f))
            OutlinedTextField(form.nTo, { form = form.copy(nTo = it) }, label = { Text("Până la ora") },
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number), singleLine = true,
                modifier = Modifier.weight(1f))
        }
        SliderRow("Luminozitate noaptea", form.nBr, 0f..10f, "/10 (0 = stins)") { form = form.copy(nBr = it) }
    }
    Section("Conectivitate și timp") {
        SwitchRow("Wi-Fi ceas", form.wifi) { form = form.copy(wifi = it) }
        SwitchRow("Bluetooth ceas", form.ble) { form = form.copy(ble = it) }
        SwitchRow("Sincronizare NTP (internet)", form.ntp) { form = form.copy(ntp = it) }
        OutlinedTextField(form.tz, { form = form.copy(tz = it) }, label = { Text("Fus orar (POSIX)") }, singleLine = true,
            modifier = Modifier.fillMaxWidth())
        if (!form.ble && t is BleTransport)
            Text("Atenție: oprind Bluetooth-ul ceasului, aplicația se deconectează.", fontSize = 12.sp, color = Color(0xFFFDE68A))
        if (!form.wifi && t is HttpTransport)
            Text("Atenție: oprind Wi-Fi-ul ceasului, aplicația se deconectează.", fontSize = 12.sp, color = Color(0xFFFDE68A))
    }
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(onClick = { vm.send(form.toJson(), "Setări salvate pe ceas.") }) { Text("Salvează setările") }
        TextButton(onClick = { form = Form.from(cfg) }) { Text("Reîncarcă") }
    }
}

@Composable
fun TimeCard(vm: VfdViewModel) {
    Section("Ora") {
        Button(onClick = { vm.syncTime() }) { Text("Setează ora de pe telefon") }
        OutlinedButton(onClick = { vm.send(JSONObject().put("cmd", "ntp"), "Cerere NTP trimisă.") }) {
            Text("Sincronizează acum din internet (NTP)")
        }
    }
}

@Composable
fun WifiCard(vm: VfdViewModel) {
    var ssid by remember { mutableStateOf("") }
    var pass by remember { mutableStateOf("") }
    Section("Rețea Wi-Fi pentru ceas") {
        OutlinedTextField(ssid, { ssid = it }, label = { Text("Nume rețea (SSID)") }, singleLine = true,
            modifier = Modifier.fillMaxWidth())
        OutlinedTextField(pass, { pass = it }, label = { Text("Parolă") }, singleLine = true,
            visualTransformation = PasswordVisualTransformation(), modifier = Modifier.fillMaxWidth())
        Button(onClick = {
            vm.send(JSONObject().put("cmd", "wifi").put("ssid", ssid).put("pass", pass),
                "Rețea trimisă. Ceasul se conectează la ea.")
        }, enabled = ssid.isNotBlank()) { Text("Salvează rețeaua") }
        Text("Dacă nu se poate conecta în 20 s, ceasul pornește din nou rețeaua VFD-Ceas. " +
                "BTN1 ținut 5 s șterge rețeaua salvată.", fontSize = 12.sp, color = Color(0xFF94A3B8))
    }
}

@Composable
fun OtaCard(vm: VfdViewModel, t: Transport, s: JSONObject?) {
    val progress by vm.otaProgress.collectAsState()
    val host = when (t) {
        is HttpTransport -> t.label.removePrefix("Wi-Fi: ")
        else -> s?.optString("ip").orEmpty()
    }
    val picker = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null && host.isNotEmpty()) vm.ota(host, uri)
    }
    Section("Actualizare firmware (OTA)") {
        Text("Alege fișierul vfd_clock_ota.bin (din Releases). Telefonul și ceasul trebuie să fie în aceeași rețea Wi-Fi.",
            fontSize = 12.sp, color = Color(0xFF94A3B8))
        if (host.isEmpty()) {
            Text("Ceasul nu are Wi-Fi activ — pornește-l (BTN1 sau setări) ca să poți face OTA.", color = Color(0xFFFDE68A), fontSize = 12.sp)
        } else {
            Text("Destinație: http://$host/update", fontSize = 12.sp)
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
            Button(onClick = { picker.launch(arrayOf("application/octet-stream", "*/*")) },
                enabled = host.isNotEmpty() && progress < 0f) { Text("Alege .bin și încarcă") }
            Spacer(Modifier.width(8.dp))
            OutlinedButton(onClick = { vm.send(JSONObject().put("cmd", "restart"), "Ceasul repornește.") }) { Text("Repornește") }
        }
        if (progress >= 0f) {
            LinearProgressIndicator(progress = { progress }, modifier = Modifier.fillMaxWidth())
            Text("${(progress * 100).roundToInt()} %")
        }
    }
}
