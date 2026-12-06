<#
  Homologar-Controles.ps1 - inventario de controles para o port.

  O runtime usa raylib, que delega ao GLFW. No Windows o GLFW registra:
    1) os 4 slots XInput (xinput1_4.dll), que ja tem mapeamento embutido ("XInput Gamepad");
    2) os dispositivos DirectInput cujo GUID exista na base de mapeamentos
       (mappings.h embutido ou gamecontrollerdb.txt carregado pelo runtime).
  Um controle que so cai no passo 2, sem entrada na base, fica "presente" porem
  entrega botoes e eixos zerados: o jogo parece ignorar o gamepad.

  Este script nao compila nada e nao escreve em disco. Ele imprime:
    - o que o XInput ve (slot, tipo, subtipo, mascara de botoes);
    - cada colecao HID com VID/PID, a pagina/uso reais (HidP_GetCaps), o tamanho
      do relatório de entrada e os GUIDs que o GLFW calcula;
    - o registro do Windows: aparelhos de jogo que ja passaram por esta maquina
      (present=False = desconectado agora) e o driver atrelado a cada um;
    - se existe radio Bluetooth (sem radio, modo Bluetooth e inatingivel);
    - no modo -Observar, quais botoes e eixos realmente responderam.

  Uso:
    powershell -ExecutionPolicy Bypass -File scripts\Homologar-Controles.ps1
    powershell -ExecutionPolicy Bypass -File scripts\Homologar-Controles.ps1 -Observar 12
    powershell -ExecutionPolicy Bypass -File scripts\Homologar-Controles.ps1 -SomenteJogo
#>
param([int]$Observar = 0, [switch]$SomenteJogo, [string]$Filtro = '')
$ErrorActionPreference = 'Stop'

Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class Probe
{
    // ---------------- XInput ----------------
    [StructLayout(LayoutKind.Sequential)]
    public struct XIGAMEPAD { public ushort wButtons; public byte bLeftTrigger; public byte bRightTrigger;
                              public short sThumbLX; public short sThumbLY; public short sThumbRX; public short sThumbRY;
                              public ushort wReserved; }
    [StructLayout(LayoutKind.Sequential)]
    public struct XISTATE { public int dwPacketNumber; public XIGAMEPAD Gamepad; }
    [StructLayout(LayoutKind.Sequential)]
    public struct XICAPS { public byte Type; public byte SubType; public uint Flags; public XISTATE Capabilities; }

    [DllImport("xinput1_4.dll", EntryPoint = "XInputGetCapabilities")] private static extern int Cap14(int user, uint flags, out XICAPS caps);
    [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] private static extern int State14(int user, out XISTATE state);
    [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetCapabilities")] private static extern int Cap91(int user, uint flags, out XICAPS caps);
    [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] private static extern int State91(int user, out XISTATE state);

    private static bool prefer91 = false;

    public static string XInputCaps(int slot)
    {
        XICAPS caps;
        int rc;
        try { rc = prefer91 ? Cap91(slot, 0, out caps) : Cap14(slot, 0, out caps); }
        catch (DllNotFoundException)
        {
            prefer91 = true;
            try { rc = Cap91(slot, 0, out caps); } catch (DllNotFoundException) { return null; }
        }
        if (rc != 0) return (rc == 1167) ? "" : "rc=" + rc;
        return "type=" + caps.Type + " subtype=" + caps.SubType + " flags=0x" + caps.Flags.ToString("x") +
               " buttons=0x" + caps.Capabilities.Gamepad.wButtons.ToString("x4");
    }

    public static int[] XInputRead(int slot)
    {
        XISTATE st;
        try
        {
            if (prefer91) { if (State91(slot, out st) != 0) return null; }
            else { if (State14(slot, out st) != 0) return null; }
        }
        catch (DllNotFoundException) { return null; }
        return new int[] { st.Gamepad.wButtons, st.Gamepad.bLeftTrigger, st.Gamepad.bRightTrigger,
                           st.Gamepad.sThumbLX, st.Gamepad.sThumbLY, st.Gamepad.sThumbRX, st.Gamepad.sThumbRY };
    }

    // ---------------- RawInput / HID ----------------
    [StructLayout(LayoutKind.Sequential)]
    private struct RAWINPUTDEVICELIST { public IntPtr hDevice; public int dwType; }

    [DllImport("user32.dll")] private static extern uint GetRawInputDeviceList(IntPtr list, ref uint count, uint size);
    [DllImport("user32.dll")] private static extern uint GetRawInputDeviceInfoW(IntPtr h, uint cmd, IntPtr data, ref uint size);
    [DllImport("hid.dll")] private static extern bool HidD_GetAttributes(IntPtr h, IntPtr attr);
    [DllImport("hid.dll")] private static extern bool HidD_GetProductString(IntPtr h, IntPtr buffer, int length);
    [DllImport("hid.dll")] private static extern bool HidD_GetPreparsedData(IntPtr h, out IntPtr preparsed);
    [DllImport("hid.dll")] private static extern bool HidD_FreePreparsedData(IntPtr preparsed);
    [DllImport("hid.dll")] private static extern int HidP_GetCaps(IntPtr preparsed, IntPtr caps);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    private static extern IntPtr CreateFileW(string name, uint access, uint share, IntPtr sa, uint disp, uint flags, IntPtr template);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool CloseHandle(IntPtr h);

    private const uint RIDI_DEVICENAME = 0x20000007;

    public class Device
    {
        public IntPtr hDevice = IntPtr.Zero;
        public string Path = "";
        public int Vendor;
        public int ProductId;
        public int Version;
        public int UsagePage;
        public int Usage;
        public int InputReportLen;
        public string ProductName = "";
        public bool CapsOk;
    }

    public static List<Device> Enumerate()
    {
        var result = new List<Device>();
        uint count = 0;
        uint size = (uint)Marshal.SizeOf(typeof(RAWINPUTDEVICELIST));
        GetRawInputDeviceList(IntPtr.Zero, ref count, size);
        if (count == 0) return result;
        IntPtr buf = Marshal.AllocHGlobal((int)(count * size));
        try
        {
            if (GetRawInputDeviceList(buf, ref count, size) == 0xFFFFFFFF) return result;
            for (int i = 0; i < (int)count; i++)
            {
                IntPtr item = IntPtr.Add(buf, (int)(i * size));
                var d = new Device();
                d.hDevice = Marshal.ReadIntPtr(item);
                int type = Marshal.ReadInt32(item, IntPtr.Size);
                if (type != 2) continue; // RIM_TYPEHID

                uint len = 0;
                GetRawInputDeviceInfoW(d.hDevice, RIDI_DEVICENAME, IntPtr.Zero, ref len);
                if (len > 1)
                {
                    IntPtr nameBuf = Marshal.AllocHGlobal((int)len * 2);
                    try { if (GetRawInputDeviceInfoW(d.hDevice, RIDI_DEVICENAME, nameBuf, ref len) != 0xFFFFFFFF) d.Path = Marshal.PtrToStringUni(nameBuf); }
                    finally { Marshal.FreeHGlobal(nameBuf); }
                }

                if (d.Path.Length > 0)
                {
                    IntPtr h = CreateFileW(d.Path, 0, 3, IntPtr.Zero, 3, 0, IntPtr.Zero);
                    if (h != (IntPtr)(-1))
                    {
                        try
                        {
                            IntPtr attr = Marshal.AllocHGlobal(16);
                            try
                            {
                                Marshal.WriteInt32(attr, 16);
                                if (HidD_GetAttributes(h, attr))
                                {
                                    d.Vendor = Marshal.ReadInt16(attr, 4) & 0xFFFF;
                                    d.ProductId = Marshal.ReadInt16(attr, 6) & 0xFFFF;
                                    d.Version = Marshal.ReadInt16(attr, 8) & 0xFFFF;
                                }
                            }
                            finally { Marshal.FreeHGlobal(attr); }

                            IntPtr prod = Marshal.AllocHGlobal(512);
                            try
                            {
                                if (HidD_GetProductString(h, prod, 512)) d.ProductName = Marshal.PtrToStringUni(prod);
                            }
                            finally { Marshal.FreeHGlobal(prod); }

                            IntPtr preparsed;
                            if (HidD_GetPreparsedData(h, out preparsed))
                            {
                                try
                                {
                                    IntPtr caps = Marshal.AllocHGlobal(256);
                                    try
                                    {
                                        // HIDP_CAPS comeca em Usage, depois UsagePage, depois
                                        // InputReportByteLength. HidP_GetCaps devolve 0x110000
                                        // (HIDP_STATUS_SUCCESS), nao zero.
                                        if (HidP_GetCaps(preparsed, caps) == 0x110000)
                                        {
                                            d.Usage = Marshal.ReadInt16(caps, 0) & 0xFFFF;
                                            d.UsagePage = Marshal.ReadInt16(caps, 2) & 0xFFFF;
                                            d.InputReportLen = Marshal.ReadInt16(caps, 4) & 0xFFFF;
                                            d.CapsOk = true;
                                        }
                                    }
                                    finally { Marshal.FreeHGlobal(caps); }
                                }
                                finally { HidD_FreePreparsedData(preparsed); }
                            }
                        }
                        finally { CloseHandle(h); }
                    }
                }

                if (d.Vendor == 0 || d.ProductId == 0)
                {
                    var m = System.Text.RegularExpressions.Regex.Match(d.Path, "VID_([0-9A-Fa-f]{4})&PID_([0-9A-Fa-f]{4})");
                    if (m.Success)
                    {
                        d.Vendor = Convert.ToInt32(m.Groups[1].Value, 16);
                        d.ProductId = Convert.ToInt32(m.Groups[2].Value, 16);
                    }
                }
                result.Add(d);
            }
        }
        finally { Marshal.FreeHGlobal(buf); }
        return result;
    }

    // O GLFW monta o GUID no formato SDL: "03000000" + VID LE + "0000" + PID LE + "000000000000".
    public static string GuidPidVid(int vendor, int product)
    {
        return "03000000" +
               ((vendor >> 0) & 0xFF).ToString("x2") + ((vendor >> 8) & 0xFF).ToString("x2") + "0000" +
               ((product >> 0) & 0xFF).ToString("x2") + ((product >> 8) & 0xFF).ToString("x2") + "000000000000";
    }

    // Sem par VID/PID exposto, o GLFW usa "05000000" + 11 primeiros caracteres do nome + "00".
    public static string GuidName(string name)
    {
        byte[] bytes = Encoding.UTF8.GetBytes(name ?? "");
        var sb = new StringBuilder("05000000");
        for (int i = 0; i < 11; i++) sb.Append(i < bytes.Length ? bytes[i].ToString("x2") : "00");
        sb.Append("00");
        return sb.ToString();
    }
}
'@

$usosJogo = @(4, 5, 8)   # Generic Desktop: joystick, game pad, multi-axis controller

function Format-Uso([int]$page, [int]$usage)
{
    if ($page -eq 1) {
        switch ($usage) {
            1 { return 'POINTER' }
            2 { return 'MOUSE' }
            4 { return 'JOYSTICK' }
            5 { return 'GAME PAD' }
            6 { return 'TECLADO' }
            7 { return 'KEYPAD' }
            8 { return 'MULTI AXIS' }
        }
        return "GENERIC DESKTOP usage=0x$('{0:x}' -f $usage)"
    }
    if ($page -eq 0x0C) { return 'CONSUMER CONTROL (teclas de midia, nao e gamepad)' }
    if ($page -eq 5) { return "GAME CONTROLS usage=0x$('{0:x}' -f $usage)" }
    if ($page -ge 0xFF00) { return "COLECAO DE FORNECEDOR (pagina 0x$('{0:x4}' -f $page)): nem DirectInput nem XInput veem isto como gamepad" }
    return "page=0x$('{0:x}' -f $page) usage=0x$('{0:x}' -f $usage)"
}

$nomes = [ordered]@{
    0x0010 = 'UP (d-pad)'; 0x0020 = 'DOWN (d-pad)'; 0x0040 = 'LEFT (d-pad)'; 0x0080 = 'RIGHT (d-pad)'
    0x0100 = 'START'; 0x0200 = 'BACK'; 0x0400 = 'L3'; 0x0800 = 'R3'
    0x1000 = 'LB'; 0x2000 = 'RB'; 0x4000 = 'LT (digital)'; 0x8000 = 'RT (digital)'
    0x0001 = 'A'; 0x0002 = 'B'; 0x0004 = 'X'; 0x0008 = 'Y'
}

Write-Output '=========== 1) XInput: o caminho que o controle Xbox usa ==========='
$slotsVivos = @()
for ($slot = 0; $slot -lt 4; $slot++) {
    $caps = [Probe]::XInputCaps($slot)
    if ($null -eq $caps) { Write-Output 'xinput1_4.dll e xinput9_1_0.dll indisponiveis: o GLFW nao tera o ramo XInput'; break }
    if ($caps -eq '') { Write-Output "slot $slot : ausente"; continue }
    $slotsVivos += $slot
    Write-Output "slot $slot : PRESENTE  $caps"
}

Write-Output ''
Write-Output '=========== 2) Colecoes HID: o que o DirectInput/GLFW pode registrar ==========='
$devices = [Probe]::Enumerate()
$selecionadas = @()
foreach ($d in $devices) {
    $jogo = ($d.UsagePage -eq 1 -and $d.Usage -in $usosJogo) -or ($d.UsagePage -eq 5) -or ($d.Path -match 'IG_')
    if ($jogo -or -not $SomenteJogo) {
        if ($Filtro -and $d.Path -notmatch $Filtro -and $d.ProductName -notmatch $Filtro) { continue }
        $selecionadas += [pscustomobject]@{ Jogo = $jogo; Dev = $d }
    }
}
if ($selecionadas.Count -eq 0) { Write-Output 'nenhuma colecao HID listada (ou o filtro excludeu todas)' }
$naoJogo = 0
foreach ($item in $selecionadas) {
    $d = $item.Dev
    $rotulo = Format-Uso $d.UsagePage $d.Usage
    if (-not $item.Jogo) {
        if ($naoJogo -eq 0) { Write-Output '--- colecoes que nao sao de jogo (resumo) ---' }
        $naoJogo++
        $nome = if ($d.ProductName) { " | $($d.ProductName)" } else { '' }
        Write-Output "  VID_$($d.Vendor.ToString('x4'))&PID_$($d.ProductId.ToString('x4'))  $rotulo$nome"
        continue
    }
    Write-Output ''
    $xinput = if ($d.Path -match 'IG_') { ' | XInput (colecao IG_): so o ramo XInput do GLFW o ve, DirectInput e pulado' } else { '' }
    Write-Output "VID_$($d.Vendor.ToString('x4'))&PID_$($d.ProductId.ToString('x4'))  $rotulo$xinput"
    if ($d.ProductName) { Write-Output "  nome HID: $($d.ProductName)" }
    if ($d.CapsOk) { Write-Output "  pagina/uso HID: 0x$('{0:x}' -f $d.UsagePage)/0x$('{0:x}' -f $d.Usage) | relatorio de entrada: $($d.InputReportLen) bytes" }
    $guidPidVid = [Probe]::GuidPidVid($d.Vendor, $d.ProductId)
    $guidNome = [Probe]::GuidName($d.ProductName)
    if ($d.Vendor -ne 0 -and $d.ProductId -ne 0) {
        Write-Output "  GUID GLFW (pidvid): $guidPidVid"
    }
    if ($d.ProductName) {
        Write-Output "  GUID GLFW (nome):   $guidNome"
    }
    Write-Output "  caminho: $($d.Path)"
}
if ($naoJogo -gt 0) { Write-Output "  ($naoJogo colecoes fora do escopo de jogo)" }
$colecoesJogo = @($selecionadas | Where-Object { $_.Jogo })
if ($colecoesJogo.Count -eq 0) {
    Write-Output ''
    Write-Output 'ATENCAO: nenhuma colecao de jogo (game pad / joystick) presente.'
    Write-Output 'No modo atual o Windows nao ve controle nenhum: o DirectInput nao tem o que enumerar e'
    Write-Output 'o jogo fica mudo. Trocar o modo do controle resolve; mapeamento nao resolve isso.'
}

if ($Observar -gt 0) {
    Write-Output ''
    Write-Output "=========== 3) Observacao: pressione TUDO por $Observar s ==========="
    if ($slotsVivos.Count -eq 0) { Write-Output 'nenhum slot XInput ativo: nada sera observado por XInput' }
    $vistos = @{}
    $eixos = @{}
    $fim = (Get-Date).AddSeconds($Observar)
    while ((Get-Date) -lt $fim) {
        foreach ($slot in $slotsVivos) {
            $r = [Probe]::XInputRead($slot)
            if ($null -eq $r) { continue }
            $b = $r[0]
            foreach ($bit in $nomes.Keys) {
                if (($b -band $bit) -and -not $vistos["${slot}:${bit}"]) {
                    $vistos["${slot}:${bit}"] = $true
                    Write-Output "slot $slot : $($nomes[$bit]) respondeu"
                }
            }
            $rotulos = @('LT', 'RT', 'LX', 'LY', 'RX', 'RY')
            for ($k = 0; $k -lt 6; $k++) {
                $v = $r[$k + 1]
                $limite = if ($k -lt 2) { 30 } else { 6000 }
                if ([Math]::Abs($v) -gt $limite -and -not $eixos["${slot}:$($rotulos[$k])"]) {
                    $eixos["${slot}:$($rotulos[$k])"] = $true
                    Write-Output "slot $slot : $($rotulos[$k]) mexeu ($v)"
                }
            }
        }
        Start-Sleep -Milliseconds 20
    }
    if ($vistos.Count -eq 0 -and $eixos.Count -eq 0) {
        Write-Output 'NENHUM botao XInput respondeu no periodo observado.'
        Write-Output 'Se o controle esta ligado e mesmo assim nada apareceu, ele nao esta em modo XInput.'
    }
}

Write-Output ''
Write-Output '=========== Registro do Windows: modos que ja passaram por esta maquina ==========='
try {
    $historico = @(Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object {
        $_.FriendlyName -match 'jogo|game|XBOX|Xbox|GameSir|Wireless Controller' -or
        $_.InstanceId -match 'XnaComposite'
    })
    if ($historico.Count -eq 0) { Write-Output 'nada de jogo no registro (Get-PnpDevice sem retorno)' }
    foreach ($h in $historico) {
        $inf = (Get-PnpDeviceProperty -InstanceId $h.InstanceId -KeyName 'DEVPKEY_Device_DriverInfPath' -ErrorAction SilentlyContinue).Data
        $srv = (Get-PnpDeviceProperty -InstanceId $h.InstanceId -KeyName 'DEVPKEY_Device_Service' -ErrorAction SilentlyContinue).Data
        $estado = if ($h.Present) { 'conectado agora ' } else { 'so no registro  ' }
        Write-Output "  $estado | $($h.InstanceId) | $($h.FriendlyName) | inf=$inf service=$srv"
    }
    Write-Output '  xusb22 = driver oficial de XInput; HidUsb com nome "XBOX 360 For Windows" = o aparelho ja se'
    Write-Output '  apresentou como controle Xbox nesta maquina, ou seja, o modo XInput dele funciona aqui.'
} catch {
    Write-Output "Get-PnpDevice indisponivel: $($_.Exception.Message)"
}

Write-Output ''
$radios = @(Get-PnpDevice -Class Bluetooth -ErrorAction SilentlyContinue | Where-Object { $_.Present })
if ($radios.Count -eq 0) {
    Write-Output 'Radio Bluetooth: NENHUM presente. Modo Bluetooth e inatingivel nesta maquina; use cabo USB-C ou dongle 2.4G.'
} else {
    Write-Output "Radio Bluetooth: $($radios.Count) ativo(s) -> $($radios.FriendlyName -join ' | ')"
}

Write-Output ''
Write-Output '=========== leitura ==========='
Write-Output 'Slot XInput presente  -> o jogo ja enxerga como gamepad padrao, sem arquivo de mapeamento.'
Write-Output 'So colecao de fornecedor -> o Windows nao ve gamepad algum: o controle esta em modo errado (troque o modo).'
Write-Output 'Dois gamepads vivos     -> o runtime usa so o primeiro slot disponivel (src/host/pc_pad.cpp:101 e'
Write-Output '  native/native_input.h:32): o segundo controle fica mudo ate o primeiro ser desconectado.'
Write-Output 'So colecao HID, sem GUID na base -> raylib informa o gamepad presente, porem mudo.'
Write-Output 'Para o segundo caso, grave gamecontrollerdb.txt na raiz do projeto com a linha:'
Write-Output '  <guid>,<nome>,a:b0,b:b1,x:b3,y:b2,leftshoulder:b4,rightshoulder:b5,back:b8,start:b9,leftstick:b10,rightstick:b11,dpup:h0.1,dpleft:h0.8,dpdown:h0.4,dpright:h0.2,leftx:a0,lefty:a1,rightx:a2,righty:a3,lefttrigger:a4,righttrigger:a5,platform:Windows'
Write-Output 'Confirme tambem em joy.cpl (Painel de Controle > Dispositivos de Jogo) quantos botoes e eixos o modo atual expoe.'
