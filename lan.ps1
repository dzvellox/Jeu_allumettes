param([switch]$Detect, [ipaddress]$LocalIP, [ipaddress]$PeerIP,
      [ipaddress]$WslIP, [int]$Port, [int]$Interne)
$ErrorActionPreference = 'Stop'
if ($Detect) {
    $ips = [Net.NetworkInformation.NetworkInterface]::GetAllNetworkInterfaces() |
        Where-Object { $_.OperationalStatus -eq 'Up' -and $_.GetIPProperties().GatewayAddresses.Count } |
        ForEach-Object { $_.GetIPProperties().UnicastAddresses } |
        Where-Object { $_.Address.AddressFamily -eq 'InterNetwork' }
    $ips | Select-Object -First 1 | ForEach-Object { $_.Address.IPAddressToString }
    exit
}

# Le jeu ferme son tube de controle au retour au menu ou a la fermeture.
$fin = [Console]::OpenStandardInput().ReadAsync((New-Object byte[] 1),0,1)
$serveur = [Net.Sockets.TcpListener]::new($LocalIP,$Port)
$serveur.ExclusiveAddressUse = $true
$regle = $null
try {
    $serveur.Start()
    $identite = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
    if ($identite.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        $params = @{
            DisplayName='Allumettes J1 temporaire'; Direction='Inbound'; Action='Allow'
            Protocol='TCP'; LocalPort=$Port; LocalAddress=$LocalIP.IPAddressToString
            RemoteAddress=$PeerIP.IPAddressToString; Program=(Get-Process -Id $PID).Path
        }
        $regle = New-NetFirewallRule @params
    }
    [Console]::WriteLine('READY')
    while (!$fin.IsCompleted) {
        if (!$serveur.Pending()) { Start-Sleep -Milliseconds 80; continue }
        $distant = $serveur.AcceptTcpClient()
        $local = New-Object Net.Sockets.TcpClient
        try {
            if (!$distant.Client.RemoteEndPoint.Address.Equals($PeerIP)) { continue }
            if (!$local.ConnectAsync($WslIP,$Interne).Wait(2000)) { continue }
            $aller = $distant.GetStream().CopyToAsync($local.GetStream())
            $retour = $local.GetStream().CopyToAsync($distant.GetStream())
            while (!$aller.IsCompleted -and !$retour.IsCompleted -and !$fin.IsCompleted) {
                Start-Sleep -Milliseconds 80
            }
        } catch {
            [Console]::Error.WriteLine($_.Exception.Message)
        } finally {
            $local.Dispose()
            $distant.Dispose()
        }
    }
} finally {
    $serveur.Stop()
    if ($regle) { Remove-NetFirewallRule -Name $regle.Name }
}
