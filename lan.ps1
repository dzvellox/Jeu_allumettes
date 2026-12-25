param(
    [ValidateSet(1,2)][int]$Joueur = 1,
    [ipaddress]$PC1 = '192.168.1.156',
    [ipaddress]$PC2 = '192.168.1.110',
    [string]$Distribution = 'Ubuntu'
)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$port = 5050
$interne = 5051
$session = 'AllumettesLAN'

function Relayer-Partie($Serveur, $Jeu, $AdresseWSL) {
    Write-Host "En attente de $PC2 sur $PC1 port $port TCP..."
    while (!$Jeu.HasExited) {
        if (!$Serveur.Pending()) { Start-Sleep -Milliseconds 100; continue }
        $distant = $Serveur.AcceptTcpClient()
        $local = New-Object Net.Sockets.TcpClient
        try {
            if (!$distant.Client.RemoteEndPoint.Address.Equals($PC2)) { continue }
            $local.Connect($AdresseWSL, $interne)
            Write-Host "Connexion de $PC2 au jeu WSL"
            $aller = $distant.GetStream().CopyToAsync($local.GetStream())
            $retour = $local.GetStream().CopyToAsync($distant.GetStream())
            while (!$aller.IsCompleted -and !$retour.IsCompleted -and !$Jeu.HasExited) {
                Start-Sleep -Milliseconds 100
            }
        } catch [Net.Sockets.SocketException] {
            Write-Warning $_.Exception.Message
        } finally {
            $local.Dispose()
            $distant.Dispose()
        }
    }
}

wsl.exe -d $Distribution -- make EXEC=lan.out
if ($LASTEXITCODE) { throw "Compilation impossible. Verifiez Ubuntu, make, gcc et libx11-dev." }
if ($Joueur -eq 2) {
    Write-Host "Connexion au joueur 1 sur $PC1 port $port..."
    wsl.exe -d $Distribution -- ./lan.out --tcp --duplex --id 2 --peer "1@${PC1}:$port" --session $session
    exit $LASTEXITCODE
}

# Le relais Windows filtre le pair LAN. Dans WSL, sa source est la passerelle NAT.
$route = wsl.exe -d $Distribution -- ip -4 route show default
if ("$route" -notmatch 'default via ([0-9.]+)') { throw 'Passerelle WSL introuvable' }
$passerelle = $Matches[1]
$route = wsl.exe -d $Distribution -- ip -4 route get $passerelle
if ("$route" -notmatch 'src ([0-9.]+)') { throw 'Adresse WSL introuvable' }
$adresseWSL = [ipaddress]$Matches[1]
$serveur = [Net.Sockets.TcpListener]::new($PC1, $port)
$serveur.ExclusiveAddressUse = $true
$serveur.Start()
$regle = $null
try {
    $identite = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
    if ($identite.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        $regle = New-NetFirewallRule -DisplayName 'Allumettes J1 temporaire' `
            -Direction Inbound -Action Allow -Protocol TCP -LocalPort $port -LocalAddress $PC1.IPAddressToString `
            -RemoteAddress $PC2.IPAddressToString -Program (Get-Process -Id $PID).Path
    } else {
        Write-Host "Si le pare-feu bloque la partie, relancez J1-Heberger.bat en administrateur."
    }
    $argumentsJeu = "-d $Distribution -- ./lan.out --tcp --duplex --id 1 --port $interne --peer 2@${passerelle}:$port --session $session"
    $jeu = Start-Process wsl.exe -ArgumentList $argumentsJeu -NoNewWindow -PassThru
    Relayer-Partie $serveur $jeu $adresseWSL
    $jeu.WaitForExit()
    exit $jeu.ExitCode
} finally {
    $serveur.Stop()
    if ($regle) { Remove-NetFirewallRule -Name $regle.Name }
}
