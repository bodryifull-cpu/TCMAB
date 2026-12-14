# CopySAB MSI Installer

Установщик Windows (MSI) для CopySAB, собирается через **WiX Toolset v4**.

## Требования

- Windows 10/11 x64
- [.NET SDK 8.0+](https://dotnet.microsoft.com/download) (нужен только для `dotnet tool`)
- WiX v4 как глобальный dotnet-tool:

```powershell
dotnet tool install -g wix --version 4.0.6
```

После установки `wix` должен быть доступен в PATH:

```powershell
wix --version
```

## Файлы установщика

- `Product.wxs` — описание пакета (WiX v4)
- `build-msi.ps1` — PowerShell-скрипт сборки
- `build.cmd` — обёртка для `cmd.exe`

## Сборка MSI

Из каталога `src/installer`:

```cmd
build.cmd
```

Или PowerShell напрямую:

```powershell
.\build-msi.ps1
```

По умолчанию скрипт ищет Release-артефакты в `..\..\build`. Можно передать свой путь:

```powershell
.\build-msi.ps1 -ArtifactsDir D:\Work\CopySAB\build
```

Если `CopySAB.Settings.exe` (WPF GUI) найден по пути `src/settings/CopySAB.Settings/bin/Release/net8.0-windows/CopySAB.Settings.exe`, он включается в пакет автоматически. Если GUI ещё не собран — компонент пропускается, об этом выводится предупреждение.

Результат: `src/installer/publish/CopySAB-0.1.0-x64.msi`.

## Что устанавливается

- `CopySAB.dll` → `C:\Program Files\CopySAB\`
- `copysab-loader.exe` → `C:\Program Files\CopySAB\`
- `CopySAB.Settings.exe` → `C:\Program Files\CopySAB\` (если есть)
- `README.md`, `LICENSE` → `C:\Program Files\CopySAB\`

## Автозапуск: почему Active Setup

Пакет устанавливается для всех пользователей (`InstallScope="perMachine"`). Если бы `copysab-loader.exe install` (который пишет ключ в `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`) вызывался в deferred-CustomAction с `Impersonate="no"`, он выполнялся бы под учётной записью **SYSTEM** и записал бы Run-ключ в профиль SYSTEM, а не реального пользователя.

Поэтому в `Product.wxs` используется **Active Setup**: в `HKLM\SOFTWARE\Microsoft\Active Setup\Installed Components\{GUID}` создаётся `StubPath`. Windows выполняет его под каждым пользователем при его первом входе после установки, и уже в этом пользовательском контексте `copysab-loader.exe install` корректно прописывает `HKCU` Run-ключ.

При удалении MSI сама удаляет машинный ключ Active Setup, а CustomAction `CopySAB_Stop` + `CopySAB_Uninstall` (под пользователем, запустившим удаление) чистит `HKCU` Run-ключ для этого пользователя. Run-ключи других пользователей, которые уже успели зайти, MSI не трогает — это стандартное ограничение per-machine установщиков.

## Установка / удаление через msiexec

### Тихая установка

```cmd
msiexec /i src\installer\publish\CopySAB-0.1.0-x64.msi /qn /l*v C:\Temp\CopySAB_install.log
```

### Установка с интерфейсом

```cmd
msiexec /i src\installer\publish\CopySAB-0.1.0-x64.msi /l*v C:\Temp\CopySAB_install.log
```

### Удаление по файлу MSI

```cmd
msiexec /x src\installer\publish\CopySAB-0.1.0-x64.msi /qn /l*v C:\Temp\CopySAB_uninstall.log
```

### Удаление по UpgradeCode

```cmd
msiexec /x {0FC09149-EC64-4ECB-A42E-5EA2315B7CF8} /qn /l*v C:\Temp\CopySAB_uninstall.log
```

## Чек-лист ручной проверки

1. **Установка**
   - [ ] Команда `msiexec /i ...` завершается с кодом `0` (смотреть в логе `Return Value 1` для всех действий).
   - [ ] В `C:\Program Files\CopySAB\` появились `CopySAB.dll`, `copysab-loader.exe`, README и LICENSE.
   - [ ] Если GUI собран, в той же папке есть `CopySAB.Settings.exe`.
   - [ ] В `HKLM\SOFTWARE\Microsoft\Active Setup\Installed Components\{6FF1722E-F027-4E57-BDCA-8E514F07C0D1}` есть `StubPath` и `Version`.

2. **Первый вход пользователя**
   - [ ] После перезахода пользователя (или нового пользователя) в `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` появляется ключ CopySAB.
   - [ ] `copysab-loader.exe status` показывает, что DLL загружена.

3. **Удаление**
   - [ ] `msiexec /x ...` завершается успешно.
   - [ ] Папка `C:\Program Files\CopySAB\` удалена.
   - [ ] Ключ Active Setup в HKLM удалён.
   - [ ] Для пользователя, запустившего удаление, Run-ключ в HKCU удалён.

## Параметры MSI

| Параметр | Значение |
|----------|----------|
| Название | CopySAB |
| Производитель | CopySAB |
| Версия | 0.1.0 |
| Платформа | x64 |
| InstallScope | perMachine |
| UpgradeCode | `{0FC09149-EC64-4ECB-A42E-5EA2315B7CF8}` |
| Active Setup GUID | `{6FF1722E-F027-4E57-BDCA-8E514F07C0D1}` |

## Валидация ICE

`wix build` выполняет встроенные ICE-валидации автоматически. Для дополнительной проверки готового MSI можно запустить:

```powershell
wix msi validate src\installer\publish\CopySAB-0.1.0-x64.msi
```

(требуется установленный WiX v4).
