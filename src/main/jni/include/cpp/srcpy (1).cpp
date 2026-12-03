#include "include/obfuscate.h"

const char *srcpy = O(R"srcpy(  
def __run_isolated_script():
    # 1. REMOVED ctypes FROM THIS LINE!
    import sys, traceback, time, os, json, fcntl, threading, math, random, builtins

    # ========================================== 
    # SECURE STATE MANAGEMENT (HIDDEN FROM GLOBALS)
    # ==========================================
    class __State:
        PACKAGE_NAME = "com.netease.newspike"
        sync_attrs = {}
        REGISTER_UPDATES = [] 
        _realtime_fifo_fd = None
        b_is_injected = False
        _registered_story_tick = None
        _last_esp_time = 0.0 
        _my_data_dump_done = False
        _last_aim_time = 0.0

    # ==========================================
    # REALTIME LOGGING & FIFO (PERSISTENT FIX)
    # ==========================================
    REALTIME_LOG_FIFO_PATH = "/data/user/0/com.ryukobs.app/cache/pylogs"
    _realtime_log_stdout = getattr(sys.stdout, "original", sys.stdout)
    _realtime_log_stderr = getattr(sys.stderr, "original", sys.stderr)

    def _ensure_realtime_log_fifo():
        try:
            os.makedirs(os.path.dirname(REALTIME_LOG_FIFO_PATH), exist_ok=True)
            if os.path.exists(REALTIME_LOG_FIFO_PATH):
                try:
                    import stat
                    if not stat.S_ISFIFO(os.stat(REALTIME_LOG_FIFO_PATH).st_mode):
                        os.remove(REALTIME_LOG_FIFO_PATH)
                        os.mkfifo(REALTIME_LOG_FIFO_PATH, 0o666)
                except Exception:
                    pass
            else:
                os.mkfifo(REALTIME_LOG_FIFO_PATH, 0o666)
        except Exception:
            pass

    def _write_realtime_log(line):
        if not line: return
        try:
            import errno
            if __State._realtime_fifo_fd is None:
                __State._realtime_fifo_fd = os.open(REALTIME_LOG_FIFO_PATH, os.O_WRONLY | os.O_NONBLOCK)

            os.write(__State._realtime_fifo_fd, (line + "\n").encode("utf-8", "replace"))
        except OSError as e:
            if e.errno == errno.ENXIO or e.errno == errno.EPIPE:
                try:
                    os.close(__State._realtime_fifo_fd)
                except Exception: pass
                __State._realtime_fifo_fd = None
        except Exception:
            pass

    class _RealtimeLogStream:
        def __init__(self, original, prefix): 
            self.original = original
            self.prefix = prefix
            self.buffer = ""

        def write(self, message):
            try:
                self.original.write(message)
            except Exception:
                pass
            try:
                if not message: return
                self.buffer += str(message)
                while "\n" in self.buffer:
                    line, self.buffer = self.buffer.split("\n", 1)
                    if line.strip():
                        _write_realtime_log(self.prefix + line)
            except Exception:
                pass

        def flush(self):
            try:
                self.original.flush()
            except Exception:
                pass
            try:
                if self.buffer.strip():
                    _write_realtime_log(self.prefix + self.buffer)
                self.buffer = ""
            except Exception:
                pass

    _ensure_realtime_log_fifo()
    sys.stdout = _RealtimeLogStream(_realtime_log_stdout, "[RYUKO] ")
    sys.stderr = _RealtimeLogStream(_realtime_log_stderr, "[ERROR] ")
    print("[RealtimeLogs] connected")



    # ==========================================
    # UTILITIES & DECORATORS
    # ==========================================
    import inspect
    import functools
    from typing import Union, Optional

    def represent(obj, detailed=True):
        cls = type(obj) 
        if isinstance(obj, type):
            if obj.__module__ != 'builtins': return f"{obj.__module__}.{obj.__qualname__}"
        else:
            if getattr(obj, '__module__', 'builtins') != 'builtins' and cls.__repr__ == object.__repr__:
                return f"{(getattr(cls, '__module__', '') + '.') if detailed else ''}{cls.__name__}({hex(id(obj))})"
        try: return repr(obj)
        except: return f"{(getattr(cls, '__module__', '') + '.') if detailed else ''}{cls.__name__}({hex(id(obj))})"

    def irepr(*args, **kwargs):
        sargs = ([represent(args[0], False)] + [represent(a) for a in args[1:]]) if args else []
        return ', '.join(sargs + [f"{k}={represent(v)}" for k, v in kwargs.items()])

    def HOOK(clazz, bLog=True, _name=None):
        def decorator(func):
            name = func.__name__
            _name_internal = _name or '_' + name
            try:
                if not hasattr(clazz, name):
                    if bLog: print(f"[HOOK] Skipped -> {getattr(clazz, '__name__', 'Unknown')}.{name} (Removed by devs)")
                    return func

                original = getattr(clazz, name, None)
                if original:
                    try: setattr(clazz, _name_internal, original)
                    except Exception: pass

                def wrapper(*args, **kwargs):
                    try:
                        return func(*args, **kwargs)
                    except Exception:
                        if original: return original(*args, **kwargs)
                        return None

                setattr(clazz, name, wrapper)
                if bLog: print(f"Hooked -> {getattr(clazz, '__name__', 'Unknown')}.{name}")
            except Exception as e:
                print(f"[HOOK ERROR] {name}: {e}")
            return func
        return decorator

    def TRY(_func=None, *, bLog=False):
        def decorator(original):
            @functools.wraps(original)
            def wrapper(*args, **kwargs):
                try:
                    result = original(*args, **kwargs)
                    return result
                except Exception: print(traceback.format_exc())
            return wrapper
        return decorator(_func) if _func else decorator

    # ==========================================
    # GAME MATH & VECTORS
    # ==========================================
    def trueChance(probability): return random.random() < probability
    def randomHitOffset(): return random.uniform(0.05, 0.1) * random.choice([1, -1])
    def V3Minus(a, b): return (a.x - b.x, a.y - b.y, a.z - b.z)
    def V32T(v):
        try: return v.x, v.y, v.z
        except: return v[0], v[1], v[2]

    from gshare.formula import Distance2D, Normalize2D, Distance3D, Normalize3D, DirAndLen3D

    class Vector2:
        def __init__(self, x: float = 0, y: float = 0):
            self.x = float(x)
            self.y = float(y)
        def __getitem__(self, key):
            if key in (0, -2): return self.x
            elif key in (1, -1): return self.y
            else: raise IndexError("Vector2 index")
        def __setitem__(self, key, value):
            if key in (0, -2): self.x = float(value)
            elif key in (1, -1): self.y = float(value)
            else: raise IndexError("Vector2 index")
        def __repr__(self): return f"Vector2({self.x}, {self.y})"

    class Vector3:
        def __init__(self, x: float = 0, y: float = 0, z: float = 0):
            self.x = float(x)
            self.y = float(y)
            self.z = float(z)
        def __getitem__(self, key):
            if key in (0, -3): return self.x
            elif key in (1, -2): return self.y
            elif key in (2, -1): return self.z
            else: raise IndexError("Vector3 index")
        def __setitem__(self, key, value):
            if key in (0, -3): self.x = float(value)
            elif key in (1, -2): self.y = float(value)
            elif key in (2, -1): self.z = float(value)
            else: raise IndexError("Vector3 index")
        def __add__(self, other):
            if isinstance(other, Vector3): return Vector3(self.x + other.x, self.y + other.y, self.z + other.z)
            return Vector3(self.x + other[0], self.y + other[1], self.z + other[2])

    # ==========================================
    # IMGUI SYNC LISTENER
    # ==========================================
    SYNC_FIFO_PATH = "/data/user/0/com.ryukobs.app/cache/sync"
    if not os.path.exists(SYNC_FIFO_PATH): os.mkfifo(SYNC_FIFO_PATH, 0o666)

    def read_fifo():
        while True:
            fifo = None
            try:
                fifo = open(SYNC_FIFO_PATH, "r")
                while True:
                    line = fifo.readline()
                    if line:
                        line = line.strip('\r\n')
                        if not line: continue
                        try: __State.sync_attrs.update(json.loads(line))
                        except json.JSONDecodeError: pass
                    else:
                        # EOF — writer closed; break to reopen
                        break
            except Exception:
                time.sleep(0.5)
            finally:
                if fifo:
                    try: fifo.close()
                    except Exception: pass
            time.sleep(0.1)

    threading.Thread(target=read_fifo, daemon=True).start()

    # ==========================================
    # GAME LOGIC UTILS & STORY TICK
    # ==========================================
    from gclient.framework.entities.space import Space
    from gclient.gameplay.logic_base.entities.combat_avatar import CombatAvatar, PlayerCombatAvatar
    from gclient.ui.uilogin.login_window import LoginWindow
    from gclient.framework.util.story_tick import StoryTick
    from gclient.framework.camera.fps_placer import FpsPlacer
    from gclient.gameplay.logic_base.equips.weapon_case import WeaponCase
    from gclient.gamesystem.uigunsmith.gunsmith_diy_window import GunSmithDiyWindow
    from gclient.gameplay.logic_base.equips.equip_case import EquipCaseFactory

    def ExecuteMasterBypass():
        if __State.b_is_injected: return
        __State.b_is_injected = True
        print("Injecting Master Bypass...")
        try:
            import MQSec

            @HOOK(MQSec, False)
            def AI2OO00OO(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._AI2OO00OO(*args, **kwargs)

            @HOOK(MQSec, False)
            def CStrtoPyStr(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._CStrtoPyStr(*args, **kwargs)

            @HOOK(MQSec, False)
            def MQSecGetDataContent(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._MQSecGetDataContent(*args, **kwargs) 

            @HOOK(MQSec, False)
            def MQSecGetDataCount(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._MQSecGetDataCount(*args, **kwargs)  

            @HOOK(MQSec, False)
            def O0O01001lIIl(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._O0O01001lIIl(*args, **kwargs)  

            @HOOK(MQSec, False)
            def O0O01003lIIl(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._O0O01003lIIl(*args, **kwargs) 

            @HOOK(MQSec, False)
            def O0O01004lIIl(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._O0O01004lIIl(*args, **kwargs) 

            @HOOK(MQSec, False)
            def O0O01005lIIl(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._O0O01005lIIl(*args, **kwargs) 

            @HOOK(MQSec, False)
            def PF1OO00OO(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._PF1OO00OO(*args, **kwargs)

            @HOOK(MQSec, False)
            def PyStrtoCStr(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._PyStrtoCStr(*args, **kwargs)

            @HOOK(MQSec, False)
            def RI2OO00OO(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._RI2OO00OO(*args, **kwargs)

            @HOOK(MQSec, False)
            def TN1OO00OO(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return MQSec._TN1OO00OO(*args, **kwargs)

            print("Bypassed NetEase Security!")    
        except Exception as e:
            print(f"Error hooking Qsec : {e}")

        try:
            import gshare.util.qsec_util as QsecUtility

            @HOOK(QsecUtility, False)
            def calculate_md5(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return QsecUtility._calculate_md5(*args, **kwargs)

            @HOOK(QsecUtility, False)
            def recursive_dict(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return QsecUtility._recursive_dict(*args, **kwargs)

            print("Bypassed NetEase Utilities Security!")    
        except  Exception as e:
            print(f"Error hooking Qsec utility: {e}")


        # 1. ORIGINAL PLAYER AVATAR (Core Entity & Mixin Duplicates)
        try:
            from gclient.framework.entities.avatar import PlayerAvatar

            # --- THE ORIGINAL CORE HOOKS ---
            @HOOK(PlayerAvatar, False)
            def EnableAntiCheat(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False 
                return self._EnableAntiCheat(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def AntiCheckAndroid(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckAndroid(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def AntiCheckEssentialData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckEssentialData(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def ACSMSetup(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetup(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def CallServerACSMHttpRequest(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CallServerACSMHttpRequest(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def SALogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServer(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def LogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._LogToServer(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def SALogToServerBsStat(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServerBsStat(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def SALogToServerLite(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServerLite(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def UploadWtfXxxx(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadWtfXxxx(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def SetDumpInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SetDumpInfo(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def CollectClientLogByBugType(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CollectClientLogByBugType(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def CheckNeedReportBug(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckNeedReportBug(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def SubmitFeedback(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SubmitFeedback(*args, **kwargs)

            # --- [NEW] MODDED APK / DATA PROTECTION ---
            @HOOK(PlayerAvatar, False)
            def UploadAppSizeLog(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    return None
                return self._UploadAppSizeLog(*args, **kwargs)

            # --- [NEW] MIXIN DUPLICATES (Double-Taping the camera) ---
            @HOOK(PlayerAvatar, False)
            def AntiPcScreenShot(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AntiPcScreenShot(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def ExecScriptAndUpload(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ExecScriptAndUpload(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def PharosNetLags(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._PharosNetLags(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def UploadTracerouteInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadTracerouteInfo(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def FindHoudiniSO(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._FindHoudiniSO(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def ProcessSDK(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ProcessSDK(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def AvatarQidslCkfl(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AvatarQidslCkfl(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def UploadSomeInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadSomeInfo(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def NotifyGotoLoginAnti(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._NotifyGotoLoginAnti(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def HyperlinkAnti(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._HyperlinkAnti(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def AutoCleanAppResCache(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AutoCleanAppResCache(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def CleanAppResCache(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CleanAppResCache(*args, **kwargs)

            @HOOK(PlayerAvatar, False)
            def CleanCombatRankPic(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CleanCombatRankPic(*args, **kwargs)

            print("Player AC & Telemetry neutralized!")    
        except Exception as e:
            print(f"[ERROR] PlayerAvatar failed: {e}")


        # 2. CIMP SPACE
        try:    
            from gclient.framework.entities.avatarmembers.cimp_space import PlayerAvatar as SpacePlayerAvatar
            from gclient.framework.entities.avatarmembers.cimp_space import PlayerAvatarMember as SpaceAvatarMember

            @HOOK(SpacePlayerAvatar, False)
            def EnableAntiCheat(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._EnableAntiCheat(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def AntiCheckAndroid(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckAndroid(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def AntiCheckEssentialData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckEssentialData(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMSetup(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetup(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def CallServerACSMHttpRequest(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CallServerACSMHttpRequest(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def UploadWtfXxxx(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadWtfXxxx(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def SetDumpInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SetDumpInfo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def SALogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServer(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def SALogToServerBsStat(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServerBsStat(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def SALogToServerLite(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServerLite(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def LogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._LogToServer(*args, **kwargs)

            # --- FULL ACSM SUITE ON SPACE AVATAR (mirrors cimp_sdk coverage) ---
            @HOOK(SpacePlayerAvatar, False)
            def ACSMSetupReport(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetupReport(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMInitUserInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMInitUserInfo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMGetResult(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return 0
                return self._ACSMGetResult(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMSetExtraInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetExtraInfo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMSetOptInt(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetOptInt(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMSetOptString(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetOptString(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMCallSDKWindows(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMCallSDKWindows(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMCleatExtraInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMCleatExtraInfo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMHttpCallback(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMHttpCallback(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ACSMNotifyHttpProxyCompleted(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMNotifyHttpProxyCompleted(*args, **kwargs)

            # --- SCREENSHOT & SCRIPT EXECUTION ON SPACE AVATAR ---
            @HOOK(SpacePlayerAvatar, False)
            def AntiPcScreenShot(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AntiPcScreenShot(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def UploadAppSizeLog(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadAppSizeLog(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def UploadTracerouteInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadTracerouteInfo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def NotifyGotoLoginAnti(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._NotifyGotoLoginAnti(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def HyperlinkAnti(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._HyperlinkAnti(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def AutoCleanAppResCache(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AutoCleanAppResCache(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def CleanAppResCache(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CleanAppResCache(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def CleanCombatRankPic(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CleanCombatRankPic(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def FindHoudiniSO(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._FindHoudiniSO(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ProcessSDK(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ProcessSDK(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def AvatarQidslCkfl(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AvatarQidslCkfl(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def UploadSomeInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadSomeInfo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def JavisRecordWithScreenShot(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._JavisRecordWithScreenShot(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ScreenShotToPopo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ScreenShotToPopo(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def OnPharosNetLags(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnPharosNetLags(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def OnSendSupplyInfos(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnSendSupplyInfos(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def OnServerLog(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnServerLog(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def SetServerConsoleTips(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SetServerConsoleTips(*args, **kwargs)

            @HOOK(SpacePlayerAvatar, False)
            def ExecScriptAndUpload(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked SpaceAvatar remote script execution!")
                    return None
                return self._ExecScriptAndUpload(*args, **kwargs)

            @HOOK(SpaceAvatarMember, False)
            def LogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._LogToServer(*args, **kwargs)

            print("Avatar AC & Telemetry neutralized!")    
        except Exception as e:
            print(f"[ERROR] cimp_space failed: {e}")

                # 3. CIMP SDK (ACSM / Anti-Cheat Security Module Network Proxy)
        try:
            from gclient.framework.entities.avatarmembers.cimp_sdk import PlayerAvatarMember as SDKAvatarMember

            # --- CORE ANTI-CHEAT INITIALIZATION ---
            @HOOK(SDKAvatarMember, False)
            def EnableAntiCheat(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._EnableAntiCheat(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMSetup(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetup(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMSetupReport(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetupReport(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMInitUserInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMInitUserInfo(*args, **kwargs)

            # --- ACSM NETWORK PROXY (THE KILL SWITCH) ---
            @HOOK(SDKAvatarMember, False)
            def CallServerACSMHttpRequest(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CallServerACSMHttpRequest(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMHttpCallback(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): 
                    print("[SHIELD] Blocked ACSM HTTP Callback (Ban Server Disconnected)!")
                    return None
                return self._ACSMHttpCallback(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMNotifyHttpProxyCompleted(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMNotifyHttpProxyCompleted(*args, **kwargs)

            # --- DATA DUMPING & OBFUSCATED CHECKS ---
            @HOOK(SDKAvatarMember, False)
            def UploadWtfXxxx(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadWtfXxxx(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def SetDumpInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SetDumpInfo(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def UploadSomeInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadSomeInfo(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ProcessSDK(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ProcessSDK(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def AvatarQidslCkfl(self, *args, **kwargs):
                # This gibberish name is highly suspicious. NetEase obfuscates critical memory scanner triggers like this.
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AvatarQidslCkfl(*args, **kwargs)

            # --- ACSM OPTION SETTERS (configures what the scanner looks for) ---
            @HOOK(SDKAvatarMember, False)
            def ACSMGetResult(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return 0
                return self._ACSMGetResult(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMSetExtraInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetExtraInfo(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMSetOptInt(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetOptInt(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMSetOptString(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMSetOptString(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMCallSDKWindows(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMCallSDKWindows(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def ACSMCleatExtraInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ACSMCleatExtraInfo(*args, **kwargs)

            # --- AD TRACKING (carries device/session fingerprint) ---
            @HOOK(SDKAvatarMember, False)
            def UploadAdTrack(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadAdTrack(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def UploadAdTrackEventLevel(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadAdTrackEventLevel(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def UploadAppSizeLog(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadAppSizeLog(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def UploadTracerouteInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadTracerouteInfo(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def AutoCleanAppResCache(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AutoCleanAppResCache(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def CleanAppResCache(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CleanAppResCache(*args, **kwargs)

            @HOOK(SDKAvatarMember, False)
            def CleanCombatRankPic(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CleanCombatRankPic(*args, **kwargs)

            print("ACSM Network Proxies successfully disconnected!")

        except Exception as e:
            print(f"[ERROR] cimp_sdk bypass failed: {e}")


        # 4. CIMP DEBUG (Visual Anti-Cheat, Screenshots, & RCE Backdoors)
        try:    
            from gclient.framework.entities.avatarmembers.cimp_debug import PlayerAvatarMember as DebugAvatarMember
            from gclient.framework.entities.avatarmembers.cimp_debug import JarvisStorage

            # --- BLOCK JARVIS UPLOADS (The server that receives the screenshots) ---
            @HOOK(JarvisStorage, False)
            def Upload(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._Upload(*args, **kwargs)

            @HOOK(JarvisStorage, False)
            def UploadRecord(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadRecord(*args, **kwargs)

            @HOOK(JarvisStorage, False)
            def UploadScreen(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadScreen(*args, **kwargs)

            # --- BLOCK SCREENSHOTS & VISUAL DETECTION ---
            @HOOK(DebugAvatarMember, False)
            def JavisRecordWithScreenShot(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("Blocked Jarvis Screen Recording!")
                    return None
                return self._JavisRecordWithScreenShot(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def ScreenShotToPopo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ScreenShotToPopo(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def AntiPcScreenShot(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AntiPcScreenShot(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def ScreenShotDebug(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ScreenShotDebug(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def TryUploadScreenShotDebug(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._TryUploadScreenShotDebug(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def UploadMessageWithScreenShot(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadMessageWithScreenShot(*args, **kwargs)

            # --- BLOCK REMOTE CODE EXECUTION & LOG STEALING ---
            @HOOK(DebugAvatarMember, False)
            def ExecScriptAndUpload(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("Blocked Remote Script Execution!")
                    return None
                return self._ExecScriptAndUpload(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def GetLast60SecLog(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._GetLast60SecLog(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def CheckNeedReportBug(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckNeedReportBug(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def CollectClientLogByBugType(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CollectClientLogByBugType(*args, **kwargs)

            # --- BLOCK PHAROS ANTI-CHEAT TELEMETRY ---
            @HOOK(DebugAvatarMember, False)
            def PharosNetLags(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._PharosNetLags(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def OnPharosNetLags(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnPharosNetLags(*args, **kwargs)

            # --- BLOCK SERVER ANALYTICS (SA) ---
            @HOOK(DebugAvatarMember, False)
            def SALogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServer(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def SALogToServerBsStat(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServerBsStat(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def SALogToServerLite(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SALogToServerLite(*args, **kwargs)

            # --- VARIANT BUG-TYPE LOG COLLECTORS (each fires a separate upload) ---
            @HOOK(DebugAvatarMember, False)
            def CollectClientLogByBugType_100(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CollectClientLogByBugType_100(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def CollectClientLogByBugType_101(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CollectClientLogByBugType_101(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def CollectClientLogByBugType_102(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CollectClientLogByBugType_102(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def CollectClientLogByBugType_1000(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CollectClientLogByBugType_1000(*args, **kwargs)

            # --- CODE INTEGRITY PROBES ---
            @HOOK(DebugAvatarMember, False)
            def TestCodeObject(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._TestCodeObject(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def TestCodeObject1(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._TestCodeObject1(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def TestCodeObject2(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._TestCodeObject2(*args, **kwargs)

            # --- DEBUG DATA COLLECTION & UPLOAD TRIGGERS ---
            @HOOK(DebugAvatarMember, False)
            def OnCollectDebugData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnCollectDebugData(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def OnUploadJarvisStorage(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnUploadJarvisStorage(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def SetMsgpack(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SetMsgpack(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def UploadPhotoProfileDebug(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadPhotoProfileDebug(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def OnServerLog(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnServerLog(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def OnSendSupplyInfos(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnSendSupplyInfos(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def SetServerConsoleTips(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SetServerConsoleTips(*args, **kwargs)

            @HOOK(DebugAvatarMember, False)
            def AllServerProperty(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AllServerProperty(*args, **kwargs)

            # --- JARVIS POLICY UPLOAD (missing previously) ---
            @HOOK(JarvisStorage, False)
            def UploadRecordPolicy(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadRecordPolicy(*args, **kwargs)

            print("Visual AC & Telemetry successfully neutralized!")

        except Exception as e:
            print(f"[ERROR] cimp_debug bypass failed: {e}")


        # 5. LOGIN UTIL
        try:
            from gclient.util.login_util import LoginManager, GateClient

            @HOOK(GateClient, False)
            def ConnectingConnectTimeout(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None 
                return self._ConnectingConnectTimeout(*args, **kwargs)

            @HOOK(GateClient, False)
            def ReconnectingConnectingTimeout(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ReconnectingConnectingTimeout(*args, **kwargs)

            @HOOK(LoginManager, False)
            def GetClosestLatency(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return 1 
                return self._GetClosestLatency(*args, **kwargs)
        except Exception as e:
            print(f"[ERROR] login_util failed: {e}")

        # 6. ANTI PLUGIN
        try:
            from gclient.gameplay.logic_base.entities.combatavatarmembers.cimp_anti_plugin import PlayerCombatAvatarMember as CombatAntiPlugin

            @HOOK(CombatAntiPlugin, False)
            def AntiPenetrateDrawMovePath(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._AntiPenetrateDrawMovePath(*args, **kwargs)

            print("Anti plugin neutralized!")    
        except Exception as e:
            print(f"[ERROR] cimp_anti_plugin failed: {e}")

        # 7. SYSTEM ANTI-PLUGIN / FINGERPRINT MODULES
        try:
            import gclient.gamesystem.entities.avatarmembers.cimp_anti_plugin as system_anti_plugin
            from gclient.gamesystem.entities.avatarmembers.cimp_anti_plugin import PlayerAvatarMember as SystemAntiPluginMember

            @HOOK(system_anti_plugin, False)
            def GeneratePhyDriveSerial(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return system_anti_plugin._GeneratePhyDriveSerial(*args, **kwargs)

            @HOOK(system_anti_plugin, False)
            def GetTextCRC(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return 0
                return system_anti_plugin._GetTextCRC(*args, **kwargs)

            @HOOK(system_anti_plugin, False)
            def SetDeviceLocalMark(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return system_anti_plugin._SetDeviceLocalMark(*args, **kwargs)

            @HOOK(system_anti_plugin, False)
            def WritePhyDriveSerial(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return system_anti_plugin._WritePhyDriveSerial(*args, **kwargs)

            @HOOK(SystemAntiPluginMember, False)
            def AntiCheckAndroid(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckAndroid(*args, **kwargs)

            @HOOK(SystemAntiPluginMember, False)
            def AntiCheckEssentialData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckEssentialData(*args, **kwargs)

            @HOOK(SystemAntiPluginMember, False)
            def FindHoudiniSO(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._FindHoudiniSO(*args, **kwargs)

            print("System anti-plugin fingerprint checks neutralized!")
        except Exception as e:
            print(f"[ERROR] system anti-plugin bypass failed: {e}")

        # 8. REPLAY / TRACE TELEMETRY
        try:
            from gclient.gamesystem.entities.avatarmembers import cimp_replay
            from gclient.gamesystem.entities.avatarmembers.cimp_replay import PlayerAvatarMember as ReplayAvatarMember

            @HOOK(ReplayAvatarMember, False)
            def UploadTracerouteInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                target = getattr(self, '_UploadTracerouteInfo', None)
                if target is None: return None
                return target(*args, **kwargs)

            @HOOK(ReplayAvatarMember, False)
            def TracerouteServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return None

            print("Replay trace telemetry neutralized!")
        except Exception as e:
            print(f"[ERROR] replay telemetry bypass failed: {e}")

        # 9. ANDROID UTIL (FIXED ARGS)
        try:
            from gclient.framework.util import android_util

            @HOOK(android_util, False)
            def CheckIsEmulator(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return android_util._CheckIsEmulator(*args, **kwargs)
                
            @HOOK(android_util, False)
            def _CheckIsEmulator(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return android_util.__CheckIsEmulator(*args, **kwargs)    

            @HOOK(android_util, False)
            def CheckShutdownEmulator(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None 
                return android_util._CheckShutdownEmulator(*args, **kwargs)
                
            @HOOK(android_util, False)
            def _CheckShutdownEmulator(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None 
                return android_util.__CheckShutdownEmulator(*args, **kwargs)
                
            @HOOK(android_util, False)
            def FindMumuLiar(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return android_util._FindMumuLiar(*args, **kwargs)

            @HOOK(android_util, False)
            def IsChromeOS(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return android_util._IsChromeOS(*args, **kwargs)

            @HOOK(android_util, False)
            def GenerateCpuInfo(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return "ARMv8-A" 
                return android_util._GenerateCpuInfo(*args, **kwargs)

            @HOOK(android_util, False)
            def _GetHardwareInfo(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return "{}"
                return android_util.__GetHardwareInfo(*args, **kwargs) # Preserving the double underscore from your hook

            print("Android utility neutralized!")    
        except Exception as e:
            print(f"[ERROR] android_util failed: {e}")

        # 8. ZLIB
        try:
            import zlib

            @HOOK(zlib, False)
            def compress(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    try:
                        data = args[0] if len(args) > 0 else kwargs.get('data', b'')
                        text_data = str(data).lower()
                        sus_keywords = ["cheat", "pharos", "helen", "ntlogger", "crash", "stacktrace", "exception", "cimp", "report"]
                        if any(keyword in text_data for keyword in sus_keywords):
                            print("Intercepted Telemetry Log compression!")
                            # It's safer to return a compressed empty string than raw b"" in case the caller strictly needs valid zlib headers!
                            return zlib._compress(b"") 
                    except Exception: pass
                return zlib._compress(*args, **kwargs)

            print("Logs AC & Telemetry neutralized!")    
        except Exception as e:
            print(f"[ERROR] zlib failed: {e}")

        # 9. NETDETECTER
        try:
            import netdetecter
            netdetecter.DETECT_OPEN = False
            netdetecter.LogOpen = False

            @HOOK(netdetecter, False)
            def detect(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return netdetecter._detect(*args, **kwargs)

            print("Net detection neutralized!")    
        except Exception as e:
            print(f"[ERROR] netdetecter failed: {e}")

        # 10. BASE GENERAL LOG (FIXED ARGS)
        try:
            import BaseGeneralLog

            @HOOK(BaseGeneralLog, False)
            def IsJailbreak(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return BaseGeneralLog._IsJailbreak(*args, **kwargs)

            @HOOK(BaseGeneralLog, False)
            def DumpManangerGetDeviceInfo(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return "{}"
                return BaseGeneralLog._DumpManangerGetDeviceInfo(*args, **kwargs)

            print("Logs and root detection neutralized!")     
        except Exception as e:
            print(f"[ERROR] BaseGeneralLog failed: {e}")

        # 11. PATCH MPK
        try:
            from patchmpk import PatchMpk

            @HOOK(PatchMpk, False)
            def check_mpk_hash_key(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True 
                return self._check_mpk_hash_key(*args, **kwargs)

            @HOOK(PatchMpk, False)
            def check_mpk_info(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True 
                return self._check_mpk_info(*args, **kwargs)

            print("Patch mpk neutralized!")     
        except Exception as e:
            print(f"[ERROR] PatchMpk failed: {e}")

        # 12. CLIENT ENV
        try:
            from gclient.client_env import ClientEnv
            @HOOK(ClientEnv, False)
            def SetDumpManagerSpaceNo(self, spaceno):
                if __State.sync_attrs.get('bBypassPlugin', False): return 
                return self._SetDumpManagerSpaceNo(spaceno)
                
            @HOOK(ClientEnv, False)
            def IsEmulator(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return self._IsEmulator(*args, **kwargs)
            
            @HOOK(ClientEnv, False)
            def SetDumpManagerTag(self, idx, value):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return self._SetDumpManagerTag(idx, value)   

            print("Client env spoofed!")     
        except Exception as e:
            print(f"[ERROR] ClientEnv failed: {e}")

        # 13. HELEN FRAMEWORK (FIXED ARGS)
        try:
            from HelenFramework import helen_define

            @HOOK(helen_define, False)
            def init_helen(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return helen_define._init_helen(*args, **kwargs)

            @HOOK(helen_define, False)
            def require_helen(f, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return helen_define._require_helen(f, *args, **kwargs)

            @HOOK(helen_define, False)
            def set_host_project(project=0, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return helen_define._set_host_project(project, *args, **kwargs)

            @HOOK(helen_define, False)
            def set_use_helen(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return
                return helen_define._set_use_helen(*args, **kwargs)

            @HOOK(helen_define, False)
            def set_use_helen_debugger(is_use=False, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return helen_define._set_use_helen_debugger(True, *args, **kwargs) 
                return helen_define._set_use_helen_debugger(is_use, *args, **kwargs)

            @HOOK(helen_define, False)
            def is_g83(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True 
                return helen_define._is_g83(*args, **kwargs)
            print("Hellen framework neutralized!")    
        except Exception as e:
            print(f"[ERROR] HelenFramework failed: {e}")
                # 16. CIMP GM (Game Master / Spectator Anti-Monitor)
        try:
            from gclient.framework.entities.avatarmembers.cimp_gm import PlayerAvatarMember as GMMember

            # --- BLOCK REMOTE CODE EXECUTION FROM ADMINS ---
            @HOOK(GMMember, False)
            def GMEvalServer(self, expression, callback, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    # If an admin tries to force your client to run a script, block it!
                    print(f"[SHIELD] Blocked Admin GM_Eval command: {expression}")
                    return None
                return self._GMEvalServer(expression, callback, *args, **kwargs)

            @HOOK(GMMember, False)
            def GMOnEvalServer(self, identity, result, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    return None
                return self._GMOnEvalServer(identity, result, *args, **kwargs)

            # --- DISRUPT REPLAY RECORDING (MANUAL BAN PROTECTION) ---
            @HOOK(GMMember, False)
            def GMOnGetRecord(self, md5, data, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("Intercepted GM Replay Data request! (Manual observation blocked)")
                    # Return None so the admin's spectator screen either freezes or gets no data
                    return None 
                return self._GMOnGetRecord(md5, data, *args, **kwargs)

            @HOOK(GMMember, False)
            def _LoadDataAndReplay(self, data, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    return None
                return self.__LoadDataAndReplay(data, *args, **kwargs) # Preserving the double underscore for your hook logic

            print("Game Master Backdoors closed!")

        except Exception as e:
            print(f"[ERROR] game master bypass failed: {e}")

                # 17. CIMP COMBAT UNIT (Combat Physics & Anti-Cheat Telemetry)
        try:
            from gclient.gameplay.logic_base.entities.combatavatarmembers.cimp_combat_unit import PlayerCombatAvatar

            # --- COMBAT TELEMETRY & SPYWARE BLOCKING ---
            @HOOK(PlayerCombatAvatar, False)
            def RecordGunLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): 
                    print("[SHIELD] Blocked Gun Log Telemetry (Aimbot/Recoil analysis)")
                    return None
                return self._RecordGunLogToServer(*args, **kwargs)

            @HOOK(PlayerCombatAvatar, False)
            def RecordGunSmithClickLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RecordGunSmithClickLogToServer(*args, **kwargs)

            @HOOK(PlayerCombatAvatar, False)
            def RecordStartHeartbeatScan(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RecordStartHeartbeatScan(*args, **kwargs)

            @HOOK(PlayerCombatAvatar, False)
            def UploadGunSmithClickLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadGunSmithClickLogToServer(*args, **kwargs)

            @HOOK(PlayerCombatAvatar, False)
            def GenerateReportDataInGame(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): 
                    print("Blocked In-Game Report Data Generation!")
                    return None
                return self._GenerateReportDataInGame(*args, **kwargs)

            @HOOK(PlayerCombatAvatar, False)
            def RobotReportSummary(self, *args, **kwargs):
                # Bots reporting unusual player activity
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RobotReportSummary(*args, **kwargs)

            # --- MOVEMENT/SPEEDHACK DETECTION BYPASS ---
            @HOOK(PlayerCombatAvatar, False)
            def CheckStutterExceed3Sec(self, *args, **kwargs):
                # Often used to detect if you paused your network/memory to speedhack
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckStutterExceed3Sec(*args, **kwargs)

            print("Combat Telemetry & Reporting neutralized!")

        except Exception as e:
            print(f"[ERROR] cimp_combat_unit bypass failed: {e}")

                # 20. GAMESYSTEM CIMP ANTI PLUGIN (HWID, Ban Marks & Emulators)
        try:
            # Note: This is from 'gamesystem', not 'gameplay'!
            from gclient.gamesystem.entities.avatarmembers.cimp_anti_plugin import PlayerAvatarMember as SystemAntiPlugin
            import gclient.gamesystem.entities.avatarmembers.cimp_anti_plugin as SystemAntiPluginModule

            # --- HWID SPOOFER & TRACKER BLOCKER (Module Level) ---
            @HOOK(SystemAntiPluginModule, False)
            def GeneratePhyDriveSerial(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    # Feed the server a fake, randomized Hardware ID
                    return "Bypass_HWID_99482X" 
                original = getattr(SystemAntiPluginModule, '_GeneratePhyDriveSerial', None)
                if original: return original(*args, **kwargs)
                return ""

            @HOOK(SystemAntiPluginModule, False)
            def WritePhyDriveSerial(phy_drive_serial, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    # Block the game from writing your real HWID to its cache
                    return None 
                original = getattr(SystemAntiPluginModule, '_WritePhyDriveSerial', None)
                if original: return original(phy_drive_serial, *args, **kwargs)

            @HOOK(SystemAntiPluginModule, False)
            def SetDeviceLocalMark(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NetEase from dropping a hidden Ban Mark!")
                    return None 
                original = getattr(SystemAntiPluginModule, '_SetDeviceLocalMark', None)
                if original: return original(*args, **kwargs)

            @HOOK(SystemAntiPluginModule, False)
            def GetTextCRC(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    # Skips the CRC check so it doesn't detect your modded scripts
                    return 1 
                original = getattr(SystemAntiPluginModule, '_GetTextCRC', None)
                if original: return original(*args, **kwargs)
                return 0

            # --- CORE SYSTEM ANTI-CHEAT (Class Level) ---
            @HOOK(SystemAntiPlugin, False)
            def AntiCheckAndroid(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckAndroid(*args, **kwargs)

            @HOOK(SystemAntiPlugin, False)
            def AntiCheckEssentialData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._AntiCheckEssentialData(*args, **kwargs)

            @HOOK(SystemAntiPlugin, False)
            def FindHoudiniSO(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    # Blinds the emulator detector
                    return False 
                return self._FindHoudiniSO(*args, **kwargs)

            # --- BAN MARKER ROOT PATH SPOOF ---
            @HOOK(SystemAntiPluginModule, False)
            def GetMarkerRoot(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    # Return a fake/nonexistent path so marker file reads always fail
                    return "/data/local/tmp/_srcpy_fake_marker_root"
                original = getattr(SystemAntiPluginModule, '_GetMarkerRoot', None)
                if original: return original(*args, **kwargs)
                return ""

            print("HWID & Tracker Spoofer activated!")

        except Exception as e:
            print(f"[ERROR] gamesystem anti_plugin hack failed: {e}")

        # 21. CIMP HOTFIX (Script Integrity Verifier - detects modded Python files)
        try:
            from gclient.gamesystem.entities.avatarmembers.cimp_hotfix import PlayerAvatarMember as HotfixMember
            from gclient.gamesystem.entities.avatarmembers.cimp_hotfix import HotfixComponent

            # VerifyHotfix checks if game scripts match their expected md5 hash.
            # This is the PRIMARY method that would detect srcpy modifications.
            @HOOK(HotfixMember, False)
            def VerifyHotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked script integrity verification!")
                    return True
                return self._VerifyHotfix(*args, **kwargs)

            @HOOK(HotfixMember, False)
            def CheckHotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckHotfix(*args, **kwargs)

            @HOOK(HotfixMember, False)
            def CheckHotfixGraphs(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckHotfixGraphs(*args, **kwargs)

            @HOOK(HotfixMember, False)
            def Hotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._Hotfix(*args, **kwargs)

            @HOOK(HotfixMember, False)
            def HotfixData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._HotfixData(*args, **kwargs)

            @HOOK(HotfixMember, False)
            def SaveHotfixToConfig(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._SaveHotfixToConfig(*args, **kwargs)

            # Also cover the base HotfixComponent class in case it's called directly
            @HOOK(HotfixComponent, False)
            def CheckHotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckHotfix(*args, **kwargs)

            @HOOK(HotfixComponent, False)
            def CheckHotfixGraphs(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckHotfixGraphs(*args, **kwargs)

            print("Script integrity verifier blinded!")

        except Exception as e:
            print(f"[ERROR] cimp_hotfix bypass failed: {e}")

        # 22. ACCOUNT ENTITY (login-time hotfix & relay checks)
        try:
            from gclient.framework.entities.account import Account

            @HOOK(Account, False)
            def CheckHotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckHotfix(*args, **kwargs)

            @HOOK(Account, False)
            def CheckHotfixGraphs(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CheckHotfixGraphs(*args, **kwargs)

            @HOOK(Account, False)
            def Hotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._Hotfix(*args, **kwargs)

            @HOOK(Account, False)
            def HotfixData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._HotfixData(*args, **kwargs)

            @HOOK(Account, False)
            def ClientRelayPrompt(self, *args, **kwargs):
                # Tells the server whether the client is on an emulator at login
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._ClientRelayPrompt(*args, **kwargs)

            @HOOK(Account, False)
            def OnServerTraceback(self, *args, **kwargs):
                # Server-pushed traceback request — blocks crash/exception data exfil
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._OnServerTraceback(*args, **kwargs)

            print("Account login-time checks neutralized!")

        except Exception as e:
            print(f"[ERROR] Account bypass failed: {e}")


        # 23. PYDETECT / NTDETECT ENGINE (NetEase Network Diagnostics & Detection)
        try:
            import pydetect.DCTool as DCTool

            # --- MODULE-LEVEL ENTRY POINTS ---
            @HOOK(DCTool, False)
            def diagnose(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect diagnose()!")
                    return None
                return DCTool._diagnose(*args, **kwargs)

            @HOOK(DCTool, False)
            def lazy_diagnose(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect lazy_diagnose()!")
                    return None
                return DCTool._lazy_diagnose(*args, **kwargs)

            @HOOK(DCTool, False)
            def cancel_diagnose(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return DCTool._cancel_diagnose(*args, **kwargs)

            @HOOK(DCTool, False)
            def messiah_diagnose(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect messiah_diagnose()!")
                    return None
                return DCTool._messiah_diagnose(*args, **kwargs)

            # --- DCTOOLMANAGER (orchestrates the detection pipeline) ---
            @HOOK(DCTool.DCToolManager, False)
            def diagnose(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._diagnose(*args, **kwargs)

            @HOOK(DCTool.DCToolManager, False)
            def repeat_diagnose(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._repeat_diagnose(*args, **kwargs)

            @HOOK(DCTool.DCToolManager, False)
            def cancelDetect(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._cancelDetect(*args, **kwargs)

            @HOOK(DCTool.DCToolManager, False)
            def add_observer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._add_observer(*args, **kwargs)

            @HOOK(DCTool.DCToolManager, False)
            def remove_observer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._remove_observer(*args, **kwargs)

            # --- DETECTOR (queues and starts detection tasks) ---
            @HOOK(DCTool.Detector, False)
            def start_detect(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect Detector.start_detect()!")
                    return None
                return self._start_detect(*args, **kwargs)

            @HOOK(DCTool.Detector, False)
            def delay_start(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._delay_start(*args, **kwargs)

            @HOOK(DCTool.Detector, False)
            def cancelDetect(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._cancelDetect(*args, **kwargs)

            @HOOK(DCTool.Detector, False)
            def attach_observer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._attach_observer(*args, **kwargs)

            @HOOK(DCTool.Detector, False)
            def detach_observer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._detach_observer(*args, **kwargs)

            # --- NTDETECTPRODUCER (data collection engine) ---
            @HOOK(DCTool.NTDetectProducer, False)
            def startEngine(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect data collection engine!")
                    return None
                return self._startEngine(*args, **kwargs)

            @HOOK(DCTool.NTDetectProducer, False)
            def startProducing(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._startProducing(*args, **kwargs)

            @HOOK(DCTool.NTDetectProducer, False)
            def stopTask(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._stopTask(*args, **kwargs)

            print("NTDetect engine fully blinded!")

        except Exception as e:
            print(f"[ERROR] pydetect/DCTool bypass failed: {e}")

        # 23b. NTDETECT TRANSPORT LAYER (HTTP Session Manager, Dispatcher, Engine Bridge, Pinger, Tracer)
        try:
            import pydetect.NTDetectHTTPSessionManager as NTDetectHTTP

            # This is the actual HTTP client that sends all collected data to NetEase servers.
            # Killing postMethod/getMethod here severs the wire at the lowest possible level.
            @HOOK(NTDetectHTTP.NTDetectHTTPSessionManager, False)
            def postMethod(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect HTTP POST!")
                    return None
                return self._postMethod(*args, **kwargs)

            @HOOK(NTDetectHTTP.NTDetectHTTPSessionManager, False)
            def getMethod(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._getMethod(*args, **kwargs)

            @HOOK(NTDetectHTTP.NTDetectHTTPSessionManager, False)
            def headMethod(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._headMethod(*args, **kwargs)

            @HOOK(NTDetectHTTP.NTDetectHTTPSessionManager, False)
            def isHostReachable(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return False
                return self._isHostReachable(*args, **kwargs)

            @HOOK(NTDetectHTTP.NTDetectHTTPSessionManager, False)
            def resolveIP(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._resolveIP(*args, **kwargs)

            @HOOK(NTDetectHTTP.NTDetectHTTPSessionManager, False)
            def resolveURL(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._resolveURL(*args, **kwargs)

            print("NTDetect HTTP transport layer severed!")

        except Exception as e:
            print(f"[ERROR] NTDetectHTTPSessionManager bypass failed: {e}")

        try:
            import pydetect.NTDetectDispatcher as NTDetectDispatcher

            # NTDetectDispatcher orchestrates all detection tasks — pings, traces, data collection, uploads.
            # Hooking startTask/dispatchEvents/connectServer/postEnvelop kills the pipeline entirely.
            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def startTask(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect task dispatch!")
                    return None
                return self._startTask(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def dispatchEvents(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._dispatchEvents(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def connectServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._connectServer(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def innerStart(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._innerStart(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def postEnvelop(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect data envelope POST!")
                    return None
                return self._postEnvelop(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def delayPostEnvelop(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._delayPostEnvelop(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def syncPostDequeueData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._syncPostDequeueData(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def notifyObservers(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._notifyObservers(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def dataCollectionFinished(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._dataCollectionFinished(*args, **kwargs)

            # --- PING PROBES (raw ICMP/UDP socket pings to fingerprint network) ---
            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def pingServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._pingServer(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def pingAppHost(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._pingAppHost(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def pingPatch(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._pingPatch(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def pingPatchList(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._pingPatchList(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def pingServerList(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._pingServerList(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def pingWebsite(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._pingWebsite(*args, **kwargs)

            # --- TRACEROUTE PROBES (reveal VPN/proxy hops) ---
            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def traceServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._traceServer(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def traceAppHost(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._traceAppHost(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def tracePatchHost(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._tracePatchHost(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def tracePatchList(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._tracePatchList(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def traceServerList(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._traceServerList(*args, **kwargs)

            # --- HTTP HEAD PROBES (reachability checks sent to NetEase CDN) ---
            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def headAppHost(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._headAppHost(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def headServerList(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._headServerList(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def headWebsite(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._headWebsite(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def headPatchList(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._headPatchList(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def headPatchURL(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._headPatchURL(*args, **kwargs)

            # --- MISC PROBES ---
            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def echoServerAlive(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._echoServerAlive(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def HTTPDNS(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._HTTPDNS(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def specificURLConnectivity(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._specificURLConnectivity(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def queryRegion(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._queryRegion(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def accessUniSDKInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._accessUniSDKInfo(*args, **kwargs)

            # --- CACHE FILE OPS (stores detection results locally between sessions) ---
            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def safelyWriteToCacheFile(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._safelyWriteToCacheFile(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def safelyReadCacheFile(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._safelyReadCacheFile(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def safelyClearCacheFile(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._safelyClearCacheFile(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def safelyDeleteSentData(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._safelyDeleteSentData(*args, **kwargs)

            @HOOK(NTDetectDispatcher.NTDetectDispatcher, False)
            def updateCacheFile(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._updateCacheFile(*args, **kwargs)

            print("NTDetect dispatcher & all probes severed!")

        except Exception as e:
            print(f"[ERROR] NTDetectDispatcher bypass failed: {e}")

        try:
            import pydetect.NTDetectEngineBridge as NTDetectEngineBridge

            # NTDetectEngineBridge pulls hardware device IDs and feeds them into the detection pipeline.
            # Blocking accessDeviceID/accessDeviceInfo prevents HWID fingerprinting at the engine level.
            @HOOK(NTDetectEngineBridge.NTDetectEngineBridge, False)
            def accessDeviceID(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return ""
                return self._accessDeviceID(*args, **kwargs)

            @HOOK(NTDetectEngineBridge.NTDetectEngineBridge, False)
            def accessDeviceInfo(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return "{}"
                return self._accessDeviceInfo(*args, **kwargs)

            @HOOK(NTDetectEngineBridge.NTDetectEngineBridge, False)
            def accessTransID(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return ""
                return self._accessTransID(*args, **kwargs)

            @HOOK(NTDetectEngineBridge.NTDetectEngineBridge, False)
            def getPropStr(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return ""
                return self._getPropStr(*args, **kwargs)

            @HOOK(NTDetectEngineBridge.NTDetectEngineBridge, False)
            def runEngine(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked NTDetect engine run!")
                    return None
                return self._runEngine(*args, **kwargs)

            print("NTDetect engine bridge & HWID probe neutralized!")

        except Exception as e:
            print(f"[ERROR] NTDetectEngineBridge bypass failed: {e}")

        try:
            import pydetect.NTDetectPinger as NTDetectPinger
            import pydetect.NTDetectTracer as NTDetectTracer

            # Raw ICMP pinger — used to measure latency to NetEase servers and detect VPNs/proxies.
            @HOOK(NTDetectPinger.NTDetectPinger, False)
            def launchPing(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._launchPing(*args, **kwargs)

            @HOOK(NTDetectPinger.NTDetectPinger, False)
            def _executePing(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self.__executePing(*args, **kwargs)

            # Raw socket traceroute — maps your network path to NetEase, exposing proxy/emulator hops.
            @HOOK(NTDetectTracer.NTDetectTracer, False)
            def launchTrace(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._launchTrace(*args, **kwargs)

            @HOOK(NTDetectTracer.NTDetectTracer, False)
            def _executeTrace(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self.__executeTrace(*args, **kwargs)

            print("NTDetect raw socket pinger & tracer neutralized!")

        except Exception as e:
            print(f"[ERROR] NTDetectPinger/Tracer bypass failed: {e}")

        # 24. MCHECKER (File Integrity & Package Verifier)
        try:
            import MChecker

            @HOOK(MChecker, False)
            def FileExistInPackage(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return MChecker._FileExistInPackage(*args, **kwargs)

            @HOOK(MChecker, False)
            def FileExistInPatch(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return MChecker._FileExistInPatch(*args, **kwargs)

            @HOOK(MChecker, False)
            def FileSizeInPatch(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return 0
                return MChecker._FileSizeInPatch(*args, **kwargs)

            @HOOK(MChecker, False)
            def FileTimeInPatch(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return 0
                return MChecker._FileTimeInPatch(*args, **kwargs)

            @HOOK(MChecker, False)
            def OpenFileDataInPackage(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return MChecker._OpenFileDataInPackage(*args, **kwargs)

            @HOOK(MChecker, False)
            def OpenFileDataInPatch(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return MChecker._OpenFileDataInPatch(*args, **kwargs)

            @HOOK(MChecker.SimplePatchMpk, False)
            def check_mpk_info(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._check_mpk_info(*args, **kwargs)

            @HOOK(MChecker.SimplePatchMpk, False)
            def load_meta_info(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._load_meta_info(*args, **kwargs)

            @HOOK(MChecker.SimplePatchMpk, False)
            def load_mpk_info(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return True
                return self._load_mpk_info(*args, **kwargs)

            print("MChecker file integrity verifier blinded!")

        except Exception as e:
            print(f"[ERROR] MChecker bypass failed: {e}")

        # 25. CIMP COMBAT ANTIPLUGIN (Movement Distance Anomaly Tracker)
        try:
            from gclient.gameplay.logic_base.entities.combatavatarmembers.cimp_combat_antiplugin import PlayerCombatAvatarMember as CombatAntiPluginMember

            @HOOK(CombatAntiPluginMember, False)
            def CalcDistanceWalk(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CalcDistanceWalk(*args, **kwargs)

            @HOOK(CombatAntiPluginMember, False)
            def CalcDistanceVehicle(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._CalcDistanceVehicle(*args, **kwargs)

            @HOOK(CombatAntiPluginMember, False)
            def RecordCrouch2Dist(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RecordCrouch2Dist(*args, **kwargs)

            @HOOK(CombatAntiPluginMember, False)
            def TickCalcDistance(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._TickCalcDistance(*args, **kwargs)

            print("Combat movement anomaly tracker neutralized!")

        except Exception as e:
            print(f"[ERROR] cimp_combat_antiplugin bypass failed: {e}")

        # 26. GAMEPLAY CIMP ANTI PLUGIN (Native Hotfix Injector)
        try:
            from gclient.gameplay.logic_base.entities.combatavatarmembers.cimp_anti_plugin import PlayerCombatAvatarMember as GameplayAntiPluginMember
            import gclient.gameplay.logic_base.entities.combatavatarmembers.cimp_anti_plugin as gameplay_anti_plugin_module

            @HOOK(GameplayAntiPluginMember, False)
            def AddNativeHotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked native hotfix injection via AddNativeHotfix!")
                    return None
                return self._AddNativeHotfix(*args, **kwargs)

            @HOOK(GameplayAntiPluginMember, False)
            def ProcessNativeHotfix(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked native hotfix processing!")
                    return None
                return self._ProcessNativeHotfix(*args, **kwargs)

            @HOOK(gameplay_anti_plugin_module, False)
            def NormalDecrypt(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return gameplay_anti_plugin_module._NormalDecrypt(*args, **kwargs)

            @HOOK(gameplay_anti_plugin_module, False)
            def NormalEncrypt(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return gameplay_anti_plugin_module._NormalEncrypt(*args, **kwargs)

            print("Native hotfix injector neutralized!")

        except Exception as e:
            print(f"[ERROR] gameplay cimp_anti_plugin bypass failed: {e}")

        # 27. GAMESYSTEM CIMP LOG (Server Telemetry Logs)
        try:
            from gclient.gamesystem.entities.avatarmembers.cimp_log import PlayerAvatarMember as GamesystemLogMember

            @HOOK(GamesystemLogMember, False)
            def RecordGunSmithClickLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RecordGunSmithClickLogToServer(*args, **kwargs)

            @HOOK(GamesystemLogMember, False)
            def UploadGunSmithClickLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._UploadGunSmithClickLogToServer(*args, **kwargs)

            @HOOK(GamesystemLogMember, False)
            def StopGunSmithClickLogTimer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._StopGunSmithClickLogTimer(*args, **kwargs)

            @HOOK(GamesystemLogMember, False)
            def TryStartGunSmithClickLogTimer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._TryStartGunSmithClickLogTimer(*args, **kwargs)

            @HOOK(GamesystemLogMember, False)
            def RecordNewMobaFirstLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RecordNewMobaFirstLogToServer(*args, **kwargs)

            @HOOK(GamesystemLogMember, False)
            def RecordRookieGuideLogToServer(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self._RecordRookieGuideLogToServer(*args, **kwargs)

            print("Gamesystem telemetry log hooks neutralized!")

        except Exception as e:
            print(f"[ERROR] gamesystem cimp_log bypass failed: {e}")

        # 28. GSHARE JARVIS STORAGE INTERNALS (Private Upload Implementation Methods)
        try:
            from gshare.jarvis_storage import JarvisStorage as GshareJarvis

            @HOOK(GshareJarvis, False)
            def _Upload(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked JarvisStorage._Upload() internals!")
                    return None
                return self.__Upload(*args, **kwargs)

            @HOOK(GshareJarvis, False)
            def _UploadRecord(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self.__UploadRecord(*args, **kwargs)

            @HOOK(GshareJarvis, False)
            def _UploadScreen(self, *args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False): return None
                return self.__UploadScreen(*args, **kwargs)

            print("JarvisStorage internal upload methods sealed!")

        except Exception as e:
            print(f"[ERROR] gshare JarvisStorage internals bypass failed: {e}")

        # 29. NETDETECTER LAZY DIAGNOSE (missing variant from earlier hook)
        try:
            import netdetecter

            @HOOK(netdetecter, False)
            def lazy_diagnose(*args, **kwargs):
                if __State.sync_attrs.get('bBypassPlugin', False):
                    print("[SHIELD] Blocked netdetecter.lazy_diagnose()!")
                    return None
                return netdetecter._lazy_diagnose(*args, **kwargs)

            print("Netdetecter lazy_diagnose sealed!")

        except Exception as e:
            print(f"[ERROR] netdetecter lazy_diagnose bypass failed: {e}")

        print("Master Bypass Injected!")

    # ==========================================
    # IMPORT TRACER TRIGGER
    # ==========================================
    _original_import = builtins.__import__

    def safe_execute_bypass(): 
        try:
            ExecuteMasterBypass()
        except Exception as e:
            print(f"Bypass stopped halfway: {e}")
            print(traceback.format_exc())

    safe_execute_bypass()

    def _hooked_import(name, globals=None, locals=None, fromlist=(), level=0):
        module = _original_import(name, globals, locals, fromlist, level)
        if name == "gclient.framework.entities.avatar" and not __State.b_is_injected:
            safe_execute_bypass()
        return module

    builtins.__import__ = _hooked_import




    if "gclient.framework.entities.avatar" in sys.modules and not __State.b_is_injected:
        safe_execute_bypass()

    # ==========================================
    # PERFORMANCE (FPS UNCAPPER)
    # ==========================================
    try:
        from gclient.client_env import ClientEnv
        from gclient.framework.util.performance_util import PerformanceUtil

        @HOOK(ClientEnv, 0)
        def SetFrameLimit(self, limit):
            if __State.sync_attrs.get('bUnlockFps', True):
                max_fps = 144 
                if limit != max_fps:
                    print(f"Override fps from {limit} to {max_fps}")
                return self._SetFrameLimit(max_fps)

            return self._SetFrameLimit(limit)
            
        @HOOK(PerformanceUtil, 0)
        def QueryMaxFrameLimit(self, *a, **k):
            if __State.sync_attrs.get('bUnlockFps', True):
                return 144
                
        @HOOK(PerformanceUtil, 0)
        def _CalcAndroidPerformanceLevel(self, gpu_info):
            return 10        
            
    except Exception:
        pass

    def RegisterStoryUpdates(force=False):
        current_tick = getattr(StoryTick, '_instance', None)
        if current_tick is None: return False

        registered_updates = getattr(current_tick, '_srcpy_registered_updates', None)
        if registered_updates is None or force or current_tick is not __State._registered_story_tick:
            registered_updates = set()
            setattr(current_tick, '_srcpy_registered_updates', registered_updates)

        for update in __State.REGISTER_UPDATES:
            if update in registered_updates: continue
            try:
                current_tick.Add(update, 120)
                registered_updates.add(update)
            except Exception: pass

        __State._registered_story_tick = current_tick
        return True

    @HOOK(LoginWindow, 0)
    def TryAutoEnterGame(self):
        RegisterStoryUpdates(force=True)
        result = self.OnEnterGameClick()
        RegisterStoryUpdates(force=True)
        return result

    @HOOK(FpsPlacer, 0)
    def OnStaticTick(self, *_, **__):
        result = self._OnStaticTick(*_, **__)
        RegisterStoryUpdates()
        return result

    def WorldToScreenPoint(worldpos):
        return Space._instance.camera.engine_camera.GetScreenPointFromWorldPoint(worldpos)

    def IsVisible(local, target, targetId, distance=50):
        raycast = Space._instance.RawRaycast(local, distance, 19, with_trigger=False, to_pos=target)
        ownerid = getattr(raycast.Body, 'ownerid', None)
        if raycast.Body and ownerid:
            if ownerid == targetId: return True
        elif raycast.Flags == 7: return True
        return False

    def get_team_id(entity): return getattr(entity, 'combat_team', None)
    def is_same_team(entity1, entity2):
        team1 = get_team_id(entity1)
        team2 = get_team_id(entity2)
        if team1 is None or team2 is None: return False
        return team1 == team2

    def TOT2(x): return x[0], x[1]

    @TRY
    def SafeScreenPoint(world_pos):
        screen_pos = WorldToScreenPoint(world_pos)
        if not screen_pos or screen_pos.z <= 0: return None
        return TOT2(screen_pos)

    # ==========================================
    # ESP UPDATE (WITH CUSTOMIZABLE DELAY)
    # ==========================================
    ENTITY_FIFO_PATH = "/data/user/0/com.ryukobs.app/cache/esync"
    if not os.path.exists(ENTITY_FIFO_PATH): os.mkfifo(ENTITY_FIFO_PATH)

    def _write_fifo_line(path, payload, timeout=0.1):
        import errno
        fd = None
        try:
            data = (payload + '\n').encode('utf-8')
            fd = os.open(path, os.O_WRONLY | os.O_NONBLOCK)
            view = memoryview(data)
            offset = 0
            deadline = time.time() + timeout
            while offset < len(view):
                try:
                    written = os.write(fd, view[offset:offset + 4096])
                    if written <= 0:
                        if time.time() >= deadline: return False
                        time.sleep(0.001)
                        continue
                    offset += written
                except Exception:
                    if time.time() >= deadline: return False
                    time.sleep(0.001)
            return True
        except Exception: return False
        finally:
            if fd is not None:
                try: os.close(fd)
                except: pass

    def EspUpdate(*_, **__):
        # ==========================================
        # 🎯 CUSTOM TELEMETRY DATA DUMPER
        # ==========================================


        curr_t = time.time()
        esp_delay = __State.sync_attrs.get('fESP_Delay', 0.025)

        if esp_delay > 0.0 and (curr_t - __State._last_esp_time < esp_delay):
            return
        __State._last_esp_time = curr_t

        inst = genv.space
        if not isinstance(inst, Space) or not inst.entities or not genv.avatar: return

        localEntity = genv.avatar.combat_avatar
        if not localEntity or not hasattr(localEntity, 'model'): return

        bSpeed = __State.sync_attrs.get('bSpeed', False)
        fSpeed = __State.sync_attrs.get('fSpeed', 1.0)
        bXray = __State.sync_attrs.get('bXray', False)

        if bSpeed:
            localEntity.model.SetMoveSpeed(fSpeed + 7.0)

        try: cam_pos = Space._instance.camera.position
        except AttributeError: return

        entities_data = []

        for entity in list(inst.entities.values()):
            if not isinstance(entity, CombatAvatar) or not getattr(entity, 'model', None): continue
            if not entity.is_alive or entity == localEntity or is_same_team(entity, localEntity): continue

            if bXray:
                entity.model.UseTechHighLightXray(
                    param=(1, 0, 0), param2=(0, 0, 0, 1), color2=(1, 0, 0, 1)
                )

            head_world = entity.model.GetBoneWorldPosition('biped Head')
            if not head_world: continue

            head_screen = WorldToScreenPoint(head_world)
            if not head_screen or head_screen.z <= 0: continue 

            bones = {
                "head": SafeScreenPoint(head_world),
                "spine": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped Spine')),
                "spine1": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped Spine1')),
                "limbs_r_upperarm": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R UpperArm')),
                "limbs_l_upperarm": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L UpperArm')),
                "limbs_r_forearm": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R Forearm')),
                "limbs_l_forearm": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L Forearm')),
                "limbs_r_hand": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R Hand')),
                "limbs_l_hand": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L Hand')),
                "limbs_r_thigh": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R Thigh')),
                "limbs_l_thigh": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L Thigh')),
                "limbs_r_calf": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R Calf')),
                "limbs_l_calf": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L Calf')),
                "limbs_r_foot": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R Foot')),
                "limbs_l_foot": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L Foot')),
                "limbs_r_toe": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped R Toe')),
                "limbs_l_toe": SafeScreenPoint(entity.model.GetBoneWorldPosition('biped L Toe')),
            }

            if None in bones.values(): continue

            entities_data.append({
                "is_on_screen": True,
                "bones": bones,
                "is_bot": getattr(entity, 'IsRobotCombatAvatar', False),
                "is_knocked": getattr(entity, 'is_dying_state', False),
                "is_visible": IsVisible(cam_pos, head_world, entity.id),
                "is_health": float(getattr(entity, 'hp', 0.0)),
                "max_health": float(getattr(entity, 'cur_maxhp', 125.0)),
                "is_armor": float(getattr(entity, 'armor', 0.0)) + float(getattr(entity, 'extra_armor', 0.0)),
                "max_armor": float(getattr(entity, 'base_maxarmor', 100.0)),
                "team_id": float(getattr(entity, "team", 0)),
                "entity_name": str(getattr(entity, "name", "")),
            })

            if len(entities_data) >= 20: break

        try: _write_fifo_line(ENTITY_FIFO_PATH, json.dumps(entities_data, separators=(',', ':')))
        except: pass

    __State.REGISTER_UPDATES.append(EspUpdate)



    # ==========================================
    # GYROSCOPE AIMBOT (SAFE HARDWARE SPOOFING)
    # ==========================================
    from gclient.framework.util.gyroscope import GyroscopePoseCombat

    @HOOK(GyroscopePoseCombat, 0)
    def GyroscopeTick(self, *_, **__):
        curr_t = time.time()

        aim_delay = __State.sync_attrs.get('fAIM_Delay', 0.016)
        if aim_delay > 0.0 and (curr_t - __State._last_aim_time < aim_delay):
            return self._GyroscopeTick(*_, **__)

        if not __State.sync_attrs.get('bAIM'): 
            return self._GyroscopeTick(*_, **__)

        if not genv.avatar: return self._GyroscopeTick(*_, **__)
        localEntity = genv.avatar.combat_avatar
        if not localEntity: return self._GyroscopeTick(*_, **__)

        curWeapon = localEntity.GetCurWeapon()
        if not curWeapon: return self._GyroscopeTick(*_, **__)

        trigger = __State.sync_attrs.get('iAIM_Trigger', 0)
        if trigger == 0:
            if not localEntity.is_shooting and not localEntity.is_ads: return self._GyroscopeTick(*_, **__)
        elif trigger == 1:
            if not localEntity.is_ads: return self._GyroscopeTick(*_, **__)
        elif trigger == 2:
            if not localEntity.is_shooting: return self._GyroscopeTick(*_, **__)

        __State._last_aim_time = curr_t

        targetEntity = targetEntityPos = targetEntityPosx = None
        targetDistance = __State.sync_attrs.get('fAIM_Fov', 1000)

        screen_w = __State.sync_attrs.get('fWidth', 2400)
        screen_h = __State.sync_attrs.get('fHeight', 1080)
        center_x = screen_w * 0.5
        center_y = screen_h * 0.5

        # Hoist per-frame constants outside the entity loop
        _bone_index       = __State.sync_attrs.get('iAIM_TargetBone', 0)
        _bone_map = {
            0: "biped Head",  1: "biped Spine2", 2: "biped L Hand",
            3: "biped R Hand",4: "biped L Foot", 5: "biped R Foot",
            6: "biped Pelvis",7: "biped Neck",   8: "biped Spine1",
        }
        _target_bone      = _bone_map.get(_bone_index, "biped Head")
        _check_visibility = __State.sync_attrs.get('bAIM_CheckVisibility', True)
        _ignore_bots      = __State.sync_attrs.get('bAIM_IgnoreBots', False)
        _ignore_knocked   = __State.sync_attrs.get('bAIM_IgnoreKnocked', True)

        for entity in list(Space._instance.entities.values()):
            if not isinstance(entity, CombatAvatar): continue
            if not entity.is_alive: continue
            if entity == localEntity: continue
            if is_same_team(entity, localEntity): continue

            head = entity.model.GetBoneWorldPosition('biped Head')
            if not head: continue

            if _check_visibility:
                if not IsVisible(Space._instance.camera.position, head, entity.id):
                    continue

            target_world_pos = entity.model.GetBoneWorldPosition(_target_bone)
            if not target_world_pos: continue

            entityPosx = WorldToScreenPoint(target_world_pos)
            if not entityPosx or entityPosx.z <= 0.0: continue

            distance = Distance2D((entityPosx.x, entityPosx.y), (center_x, center_y))

            if distance < targetDistance:
                targetDistance = distance
                targetEntity = entity
                targetEntityPos = target_world_pos
                targetEntityPosx = entityPosx

        if not targetEntity:
            try:
                with open("/data/user/0/com.ryukobs.app/cache/aim_target", "w") as f:
                    f.write(json.dumps({"valid": False, "visible": False}) + "\n")
            except: pass
            return self._GyroscopeTick(*_, **__)

        if _ignore_bots    and getattr(targetEntity, 'IsRobotCombatAvatar', False):
            return self._GyroscopeTick(*_, **__)
        if _ignore_knocked and getattr(targetEntity, 'is_dying_state', False):
            return self._GyroscopeTick(*_, **__)

        try:
            target_info = {
                "x": targetEntityPosx.x,
                "y": targetEntityPosx.y,
                "valid": True,
                "visible": True if not _check_visibility else IsVisible(
                    Space._instance.camera.position, targetEntityPos, targetEntity.id
                )
            }
            with open("/data/user/0/com.ryukobs.app/cache/aim_target", "w") as f:
                f.write(json.dumps(target_info) + "\n")
        except Exception: pass

        hitDirX = targetEntityPosx.x - center_x
        hitDirY = targetEntityPosx.y - center_y
        dist_raw = math.hypot(hitDirX, hitDirY)

        if dist_raw < 1.0: dist_raw = 1.0 

        hitDir_normalized = (hitDirX / dist_raw, hitDirY / dist_raw)
        fov = Space._instance.camera.engine_camera.FieldOfView if Space._instance and Space._instance.camera else 90.0

        base_snap = __State.sync_attrs.get('fAIM_SnapStrength', 0.1)
        zoom_factor = max(1.0, 90.0 / fov)
        speed_curve = math.pow(dist_raw, 0.8) * 0.001 * base_snap / zoom_factor

        perp_x = -hitDir_normalized[1]
        perp_y = hitDir_normalized[0]

        current_time = time.time()
        arc_strength = __State.sync_attrs.get('fAIM_SwipeArc', 0.0001)
        curve_direction = math.sin(current_time * 2.0) 

        arc_x = perp_x * curve_direction * arc_strength * (dist_raw * 0.02)
        arc_y = perp_y * curve_direction * arc_strength * (dist_raw * 0.02)

        jitter = __State.sync_attrs.get('fAIM_Jitter', 0.0001)
        error_scale = __State.sync_attrs.get('fAIM_HumanError', 3.0) * 0.0001

        noise_x = random.uniform(-1.0, 1.0) * (jitter + error_scale) * (dist_raw * 0.01)
        noise_y = random.uniform(-1.0, 1.0) * (jitter + error_scale) * (dist_raw * 0.01)

        x = (hitDir_normalized[0] * speed_curve) + arc_x + noise_x
        y = (hitDir_normalized[1] * speed_curve) + arc_y + noise_y

        max_delta = max(1.0, 4.0 / zoom_factor)
        x = max(-max_delta, min(max_delta, x))
        y = max(-max_delta, min(max_delta, y))

        if abs(x) > 0.00001 or abs(y) > 0.00001:
            self.MoveCamera(x, -y)

        return self._GyroscopeTick(*_, **__)


    # ==========================================
    # WEAPON & RECOIL HOOKS
    # ==========================================
    
    @HOOK(WeaponCase, False)
    def SetSwitchWeaponDuration(self, raise_speed, drop_speed, **__):
        return self._SetSwitchWeaponDuration(raise_speed, drop_speed, **__) * (0.0001 if __State.sync_attrs.get('bSwitch') else 1)

    @HOOK(WeaponCase, False)
    def GetRealRecoilData(self, is_real_ads, shoot_idx):
        return [x * (0.0001 if __State.sync_attrs.get('bNoRecoil') else 1) for x in self._GetRealRecoilData(is_real_ads, shoot_idx)]

    @HOOK(WeaponCase, False)
    def GetRealShootScatterRadian(self, shoot_idx, **__):
        return self._GetRealShootScatterRadian(shoot_idx, **__) * (0.0001 if __State.sync_attrs.get('bNoSpread') else 1)

    @HOOK(WeaponCase, False)
    def GetWeaponAttrValue(self, name, default=None):
        if __State.sync_attrs.get("bFastFireRate") and name in ('FireIntervalTimeConf','BurstIntervalTimeConf'): return 0.016
        if __State.sync_attrs.get('bFastADS')      and name in ('AdsUpAnimTimeConf','AdsDownAnimTimeConf','AdsUpFovTime','AdsDownFovTime'): return 0.0001
        if __State.sync_attrs.get('bFastReload')   and name in ('ReloadAnimTimeConf','EmptyReloadAnimTimeConf'): return 0.0001
        if __State.sync_attrs.get('bFastSwitch')   and name == 'ChangeWeaponSpeed': return 999.0
        if __State.sync_attrs.get('bFastRaise')    and name in ('raise_duration','fast_raise_duration','first_raise_duration'): return 0.0001
        if __State.sync_attrs.get('bInstantRechamber') and name == 'RechamberAnimTimeConf': return 0.0001
        if __State.sync_attrs.get('bNoPullDelay')  and name in ('pull_duration_base','pull_duration_prepare','pull_duration_recovery'): return 0.0001
        if __State.sync_attrs.get('bNoTriggerDelay') and name == 'TriggerDelayTime': return 0.0
        if __State.sync_attrs.get('bFastBolt')     and name == 'BoltActionTimeConf': return 0.0001
        if __State.sync_attrs.get('bFastSqueeze')  and name in ('SqueezeStartTimeConf','SqueezeLoopTimeConf'): return 0.0001
        if __State.sync_attrs.get('bNoRecoilAnim') and name in ('HorizontalRecoilAnimScale','VerticalRecoilAnimScale'): return 0.0
        return self._GetWeaponAttrValue(name, default)


 
    # ==========================================
    # MAGIC BULLET / BULLET TRACK
    # ==========================================
    BONES = {
        'Head': {
            'name': 'Head',
            'scale': (1.1000000124848068, 1.099999922508427, 1.0999998395187762), 
            'bone_name': 'biped Head',
            'dmg_name': 'head_damage'
        },
        'UpperTop': {
            'name': 'UpperTop',
            'scale': (1.100007990904212, 1.1001234035373453, 1.1001123001942972),
            'bone_name': 'biped Spine',
            'dmg_name': 'uppertop_damage'
        },
    }

    from gclient.gameplay.logic_base.entities.cdrone import DRONE_CAMERA_OFFSET
    Vector3 = type(DRONE_CAMERA_OFFSET)

    def GetHitData(wp, entity, bone):
        startPos = Space._instance.camera.position
        bonePos = entity.model.GetBoneWorldPosition(bone['bone_name'])

        for _ in range(30):
            hitOffset = Vector3(randomHitOffset(), randomHitOffset(), randomHitOffset())
            hitPos = bonePos + hitOffset

            hitDir, distance = DirAndLen3D(startPos, hitPos)
            if distance > wp['damage_range']: break

            raycast = Space._instance.RawRaycast(startPos, wp['damage_range'], 19, with_trigger=False, to_pos=hitPos)

            if raycast.Body and getattr(raycast.Body, 'ownerid', None):
                if getattr(raycast.Body, 'ownerid', None) == entity.id: return raycast, distance, startPos, hitDir, hitPos, hitOffset
            else:
                if raycast.Flags == 7: return raycast, distance, startPos, hitDir, hitPos, hitOffset

        return 0, 0, 0, 0, 0, 0

    def dropDamage(wp, dmg, distance):
        if distance > wp['damage_range']: return 0
        if distance < wp['damage_range_1']: return dmg
        if distance < wp['damage_range_2']: return dmg * wp['damage_dropoff_1']
        if distance < wp['damage_range_3']: return dmg * wp['damage_dropoff_2']
        return dmg * wp['damage_dropoff_3']

    def GetTargetEntity(maxDist = None):
        targetEntity, nearestDistance = None, maxDist or float('inf')

        for entityId, entity in Space._instance.entities.copy().items():
            if not isinstance(entity, CombatAvatar): continue
            if not entity.is_alive: continue

            entityPosx = WorldToScreenPoint(Vector3(*entity.position))
            if entityPosx.z <= 0.0: continue

            distance = Distance2D((entityPosx.x, entityPosx.y), (__State.sync_attrs.get('fWidth', 2400) * 0.5, __State.sync_attrs.get('fHeight', 1080) * 0.5))
            if distance < nearestDistance:
                nearestDistance = distance
                targetEntity = entity

        return targetEntity

    @HOOK(PlayerCombatAvatar, 0)
    def CallServerGameLogic(self, method, *args, **kwargs):
        try:
            if __State.sync_attrs.get('bBulletTrack') and method == 'BatchDealSpellResult' and Space._instance.entities:
                for hit in args[0].copy():
                    if 'caster' not in hit: continue

                    localEntity = genv.avatar.combat_avatar if genv.avatar else None
                    if not localEntity: continue
                    if localEntity.id != hit['caster']: continue

                    probability = __State.sync_attrs.get('fBulletTrack_Probability', 70) / 100
                    if 'damage_result' in hit:
                        if not trueChance(probability): continue

                        for _, hitData in hit['damage_result'].items():
                            targetId = hitData.get('target_id', None)

                            if hitData.get('hit_part', 'Head') == 'Head': continue

                            weapon_guid = hitData.get('weapon_guid') or hit.get('weapon_guid')
                            if not weapon_guid: continue

                            curWeapon = localEntity.GetWeaponByGuid(weapon_guid)
                            if not curWeapon: continue
                            curWeaponProto = curWeapon.weapon_proto

                            hitEntity = genv.space.entities.get(_, None) if genv.space else None
                            if not hitEntity: continue
                            if not isinstance(hitEntity, CombatAvatar): continue
                            if not hitEntity.is_alive: continue
                            if __State.sync_attrs.get('bBulletTrack_IgnoreBots') and hitEntity.IsRobotCombatAvatar: continue

                            bone = BONES['Head']

                            raycast, distance, startPos, hitDir, hitPos, hitOffset = GetHitData(curWeaponProto, hitEntity, bone)
                            if not raycast: continue

                            damage = float(curWeaponProto[bone['dmg_name']])
                            damage = dropDamage(curWeaponProto, damage, distance)
                            if not damage: continue

                            hitData['hit_dir'] = hitDir
                            hitData['hit_pos'] = V32T(hitPos)
                            hitData['hit_part'] = bone['name']
                            hitData['damage'] = damage
                            hitData['verify_hit_offset'] = V32T(hitOffset)

                            for hitEffect in hit.get('effect_id', ()):
                                hitEffect['hit_pos'] = hitData['hit_pos']
                                hitEffect['hit_normal'] = V32T(Space._instance.RawRaycast(Space._instance.camera.position, 300, 19, with_trigger=False, to_pos=hitPos).Normal)
                                hitEffect['hit_dir'] = hitData['hit_dir']

                    elif 'ballistic_effect' in hit or ('sound_result' in hit and 'make_ballistick_effect' in hit.get('extra', ())):

                        if localEntity.is_ads: probability += 0.10
                        if not trueChance(probability): continue

                        curWeapon = localEntity.GetCurWeapon()
                        if not curWeapon: continue
                        curWeaponProto = curWeapon.weapon_proto

                        targetEntity = GetTargetEntity(__State.sync_attrs.get('fAIM_Fov'))
                        if not targetEntity: continue
                        if __State.sync_attrs.get('bBulletTrack_IgnoreBots') and targetEntity.IsRobotCombatAvatar: continue
                        if __State.sync_attrs.get('bBulletTrack_IgnoreKnocked') and targetEntity.is_dying_state: continue

                        bone = BONES['Head']

                        raycast, distance, startPos, hitDir, hitPos, hitOffset = GetHitData(curWeaponProto, targetEntity, bone)
                        if not raycast: continue

                        damage = float(curWeaponProto[bone['dmg_name']])
                        damage = dropDamage(curWeaponProto, damage, distance)
                        if not damage: continue

                        hitEffect = hit.get('hit_effect', [{}])[0]

                        args[0][0] = {
                            'weapon_guid': hit['weapon_guid'],
                            'ammo': hit.get('ammo', False),
                            'spell_id': hit['spell_id'],
                            'level': hit['level'],
                            'caster': hit['caster'],
                            'caster_pos': hit['caster_pos'],
                            'damage_result': {
                                targetEntity.id: {
                                    'weapon_id': curWeapon.equip_id,
                                    'weapon_guid': curWeapon.guid,
                                    'damage': damage,
                                    'hit_part': bone['name'],
                                    'hit_dir': hitDir,
                                    'target_pos': targetEntity.position,
                                    'shoot_idx': '',
                                    'verify_hit_offset': V32T(hitOffset),
                                    'hit_pos': V32T(hitPos),
                                    'penetrate_power': 100.0, 'penetrate_materials': [1001, 1],
                                }
                            },
                            'effect': [
                                {
                                    'hit_pos': V32T(hitPos),
                                    'hit_normal': V32T(raycast.Normal),
                                    'hit_dir': hitDir,
                                    'hit_material_type': 1001,
                                    'weapon_id': curWeapon.equip_id,
                                    'effect_id': hitEffect.get('effect_id', 0),
                                    'target_id': targetEntity.id
                                }
                            ],
                            'verify_start_pos': V32T(startPos),
                            'extra': {
                                'gun_id': curWeapon.gun_id,
                                'make_ballistick_effect': {
                                    'verify_timestamp': time.time()
                                }
                            }
                        }

        except Exception as _bt_err:
            print(f"[BulletTrack] Error (damage preserved): {_bt_err}")

        return self._CallServerGameLogic(method, *args, **kwargs)


    # ==========================================
    # SKIN HACK (WEAPON GUISE)
    # ==========================================
    WEP = {}
    # HERO maps: hero_id → [hero_name, skin_item_id_1, skin_item_id_2, ...]
    # arm_clothes on the entity == skin_item_id from this dict.
    # Fallback table — gets REPLACED entirely by BuildAutoHeroDictionary() if
    # gclient.data.hero_skin_data.data is available at runtime.
    HERO = {
        1:  ['OUTRIDER',  701990011,701990021,701990031,701990041,701990051],
        2:  ['RUIN',      702990011,702990021,702990031,702990041],
        3:  ['GHOST',     703990011,703990021,703990031,703990041,703990051],
        4:  ['SOAP',      704990011,704990021,704990031,704990041],
        5:  ['PRICE',     705990011,705990021,705990031,705990041,705990051],
        6:  ['NOVA',      706990011,706990021,706990031],
        7:  ['MACE',      707990011,707990021,707990031,707990041],
        8:  ['ZERO',      708990011,708990021,708990031,708990041,708990051],
        9:  ['BLADE',     709990011,709990021,709990031],
        10: ['REAPER',    710990011,710990021,710990031,710990041],
        11: ['CHECKMATE', 711990011,711990021,711990031,711990041],
        12: ['SPECTRE',   712990011,712990021,712990031],
        13: ['SARGE',     713990011,713990021,713990031,713990041],
        14: ['WITCH',     714990011,714990021,714990031,714990041,714990051],
        15: ['DESPERADO', 715990011,715990021,715990031],
        16: ['MSFORTUNE', 716990011,716990021,716990031,716990041],
        17: ['DAEMON',    717990011,717990021,717990031,717990041,717990051],
        18: ['COMMON',    718990011,718990021],
        19: ['ARTERY',    719990011,719990021,719990031],
        20: ['SPARKS',    720990011,720990021,720990031,720990041],
    }
    # Reverse lookup: arm_clothes (skin_item_id) → hero_id, built alongside HERO
    _HERO_REVERSE = {}

    # -----------------------------------------------------------------
    # AUTO-BUILD HERO DICT from gclient.data.hero_skin_data
    # Parallel to BuildAutoWepDictionary() / gun_skin_template_data.data.
    #
    # hero_skin_data.data maps:
    #   skin_item_id (int) → {
    #       'hero_id':   <int>,   # which hero this skin belongs to
    #       'name':      <str>,   # skin display name
    #       'arm_clothes': <int>, # the value sent to _CreateDoll / arm_clothes
    #       'quality':   <int>,   # rarity (3=blue, 4=purple, 5=gold, 6=legendary)
    #       ...
    #   }
    # If 'arm_clothes' key is absent the skin_item_id itself IS the arm_clothes.
    # -----------------------------------------------------------------
    try:
        import gclient.data.hero_skin_data as hsd
        import gclient.data.hero_data as hd

        def BuildAutoHeroDictionary():
            # Build hero_id → name from hero_data if available
            hero_names = {}
            try:
                for hid, hinfo in hd.data.items():
                    hero_names[hid] = (hinfo.get('name') or hinfo.get('hero_name')
                                       or f'HERO_{hid}').upper()
            except Exception:
                pass

            tmp = {}  # hero_id → set of skin_item_ids
            for skin_item_id, skin_info in hsd.data.items():
                hero_id = skin_info.get('hero_id')
                if not hero_id:
                    continue
                arm_clothes = skin_info.get('arm_clothes') or skin_item_id
                name = (skin_info.get('name') or '').upper()
                if hero_id not in tmp:
                    tmp[hero_id] = []
                tmp[hero_id].append((arm_clothes, skin_item_id, name))

            if not tmp:
                print("[SKIN HACK] hero_skin_data.data empty — keeping fallback HERO dict")
                return

            # Replace the fallback HERO dict entirely
            HERO.clear()
            _HERO_REVERSE.clear()
            for hero_id, entries in tmp.items():
                hname = hero_names.get(hero_id, f'HERO_{hero_id}')
                # Sort: gold/legend first (skin_item_id pattern: 7XX99001Y → Y=1 base)
                entries.sort(key=lambda e: e[0])
                skin_ids = [e[0] for e in entries]
                HERO[hero_id] = [hname] + skin_ids
                for arm_clothes_val in skin_ids:
                    _HERO_REVERSE[arm_clothes_val] = hero_id

            print(f"[SKIN HACK] HERO auto-built: {len(HERO)} heroes, "
                  f"{sum(len(v)-1 for v in HERO.values())} skins")

            # Write herolist to cache file (same pattern as skinlists for WEP)
            try:
                hero_list = []
                for hero_id, data in HERO.items():
                    hero_list.append({
                        "id": hero_id,
                        "name": data[0],
                        "skins": data[1:]
                    })
                os.makedirs("/data/user/0/com.ryukobs.app/cache", exist_ok=True)
                with open("/data/user/0/com.ryukobs.app/cache/herolist", "w") as hf:
                    hf.write(json.dumps(hero_list, separators=(',', ':')))
                print(f"[SKIN HACK] herolist written: {len(hero_list)} heroes")
            except Exception as we:
                print(f"[SKIN HACK] Failed to write herolist: {we}")

        BuildAutoHeroDictionary()

        # If auto-build succeeded, also build reverse lookup for fallback dict entries
        if not _HERO_REVERSE:
            for hero_id, data in HERO.items():
                for skin_id in data[1:]:
                    _HERO_REVERSE[skin_id] = hero_id

    except Exception as _he:
        print(f"[SKIN HACK] hero_skin_data not available ({_he}), using fallback HERO dict")
        # Build reverse lookup from fallback dict
        for hero_id, data in HERO.items():
            for skin_id in data[1:]:
                _HERO_REVERSE[skin_id] = hero_id

    try:
        import gclient.data.equip_data as ed
        import gclient.data.gun_skin_template_data as gst

        def BuildAutoWepDictionary():
            equip_names = {}
            gun_to_equip_map = {}

            for equip_id, equip_info in ed.data.items():
                name = equip_info.get('name') or str(equip_id)
                equip_names[equip_id] = name
                gun_id = equip_info.get('gun_id')
                if gun_id:
                    gun_to_equip_map[gun_id] = equip_id

            temp_skins = {}

            for skin_id, skin_info in gst.data.items():
                target_equip_id = None

                replace_id = skin_info.get('replace_equip_id')
                if replace_id:
                    orig_equip = ed.data.get(replace_id, {})
                    m_id = orig_equip.get('melee_weapon_id')
                    e_case = orig_equip.get('equip_case')

                    if m_id == 1 and e_case == 'Melee':
                        target_equip_id = 33
                    elif m_id == 1 and e_case == 'DualMelee':
                        target_equip_id = 97
                    elif m_id == 1 and e_case == 'Heirloom':
                        target_equip_id = 141
                    elif m_id == 2: target_equip_id = 84
                    elif m_id == 3: target_equip_id = 86
                    elif m_id == 4: target_equip_id = 89
                    elif m_id == 5: target_equip_id = 107
                else:
                    gun_id = skin_info.get('gun_id')
                    if gun_id and gun_id in gun_to_equip_map:
                        target_equip_id = gun_to_equip_map[gun_id]

                if not target_equip_id: 
                    continue

                if target_equip_id not in temp_skins:
                    temp_skins[target_equip_id] = {'with_inspect': [], 'type_1_only': []}

                inspect_anim = skin_info.get('SkinAdsEmptyReloadAnimName')
                gun_skin_type = skin_info.get('gun_skin_type') or 0

                if gun_skin_type == 1:
                    temp_skins[target_equip_id]['type_1_only'].append(skin_id)

            for equip_id, buckets in temp_skins.items():
                best_skins = buckets['with_inspect'] if len(buckets['with_inspect']) > 0 else buckets['type_1_only']
                if best_skins:
                    name = equip_names.get(equip_id, str(equip_id))
                    WEP[equip_id] = [name] + best_skins

            print(f"[SKIN HACK] WEP Built! {len(WEP)} items.")

        BuildAutoWepDictionary()

        try:
            skin_list = []
            for equip_id, data in WEP.items():
                skin_list.append({"id": equip_id, "name": data[0], "skins": data[1:]})
            os.makedirs("/data/user/0/com.ryukobs.app/cache", exist_ok=True)
            with open("/data/user/0/com.ryukobs.app/cache/skinlists", "w") as sf:
                sf.write(json.dumps(skin_list, separators=(',', ':')))
            print(f"[SKIN HACK] skinlists written: {len(skin_list)} guns")
        except Exception as we:
            print(f"[SKIN HACK] Failed to write skinlists: {we}")

    except Exception as e:
        pass

    _skinsel = {}
    _skinsel_mtime = 0.0
    _skinselected = None
    
    def _load_skinsel():
        nonlocal _skinsel, _skinsel_mtime
        path = "/data/user/0/com.ryukobs.app/cache/skinsel"
        try:
            mtime = os.stat(path).st_mtime
            if mtime != _skinsel_mtime:
                with open(path, "r") as _sf:
                    _skinsel = json.loads(_sf.read())
                _skinsel_mtime = mtime
        except Exception:
            pass

    try:
        @HOOK(EquipCaseFactory, 0)
        def Create(wid, *args, **kwargs):
            nonlocal _skinselected
            args = list(args)
            
            try:
                if __State.sync_attrs.get('bSkinHack'):
                    if wid in WEP:
                        wids = WEP[wid][1:]
                        b_random = __State.sync_attrs.get('bSkinRandom', False)

                        if not b_random:
                            _load_skinsel()
                            sel_skin = _skinsel.get(str(wid))
                            if sel_skin and sel_skin in wids:
                                if len(args) > 4:
                                    args[4] = sel_skin
                                    _skinselected = sel_skin
                            elif wids:
                                if len(args) > 4:
                                    args[4] = wids[0]
                                    _skinselected = wids[0]
                        elif wids:
                            if len(args) > 4:
                                args[4] = random.choice(wids)
                                _skinselected = args[4]
                    
                    
            except StopIteration:
                pass
            except Exception:
                pass

            result = EquipCaseFactory._Create(wid, *args, **kwargs)

            if __State.sync_attrs.get('bSkinHack') and __State.sync_attrs.get("bShowSkinEffect") and result:
               proto = getattr(result, 'weapon_proto', {}) or {}

                # 1. Mengisi ID Efek Visual (Termasuk Kill Broadcast & Icon)
               effect_keys = [
                   'bullet_trace_id',      # Jejak peluru
                   'hit_effect_id',        # Efek saat peluru kena musuh
                   'kill_effect_id',       # Efek mayat musuh (mati jadi abu/es/dll)
                   'kill_icon_id',         # Icon tengkorak saat kill
                   'kill_broadcast_id',    # Efek tulisan ungu di tengah layar (seperti foto)
                   'muzzle_effect_id',     # Api moncong senjata
                   'reload_effect_id',     # Efek saat isi peluru
                   'fire_effect_id',       # Efek saat menembak
                   'impact_effect_id',     # Efek peluru kena tembok
                   'explosion_effect_id',  # Efek ledakan
                   'special_kill_id',      # ID khusus untuk skin kolektor/evo
                   'broadcast_bg_id'       # Background banner saat kill
               ]

               for key in effect_keys:
                   if hasattr(result, key):
                       # Mengambil nilai ID dari proto skin tersebut
                       val = proto.get(key, getattr(result, key, 0))
                       setattr(result, key, val)

               # 2. Mengaktifkan Switch (Flags) Tampilan
               flags = [
                   'show_guise_bullet_trace',
                   'show_guise_hit_effect',
                   'show_guise_muzzle_flash',
                   'show_guise_kill_broadcast', # PENTING: Supaya banner kill muncul
                   'show_guise_kill_effect',
                   'show_guise_kill_icon',
                   'show_guise_loot_box',
                   'show_guise_grenade_skin',
                   'show_guise_smoke_skin',
                   'show_guise_attachment',
                   'show_guise_pendant',
                   'show_guise_reload_effect',
                   'show_guise_fire_effect',
                   'show_guise_explosion_effect'
               ]

               for flag in flags:
                   if hasattr(result, flag):
                       setattr(result, flag, True)

               # 3. Fitur Tambahan & Inspect Senjata
               optional_flags = [
                   'enable_special_inspect',    # Animasi cek senjata keren
                   'unlock_all_guise_effects',  # Unlock semua level skin
                   'enable_kill_broadcast',     # Pastikan broadcast aktif
                   'enable_dynamic_effect',     # Efek skin yang bergerak/bercahaya
                   'enable_skin_custom'
               ]

               for opt in optional_flags:
                   if hasattr(result, opt):
                       setattr(result, opt, True)

               # 4. Auto Inject sisa ID yang belum terdaftar
               if isinstance(proto, dict):
                   for key, value in proto.items():
                       if key.endswith('_id') and hasattr(result, key):
                           if getattr(result, key) == 0: # Isi jika masih kosong
                               setattr(result, key, value)

            return result 

    except Exception as e:
        pass
  
        
    from gclient.gameplay.logic_base.equips.weapon_case_base import WeaponCaseBase
    from gclient.gameplay.logic_base.equips.melee_case import MeleeCase
    
    @HOOK(WeaponCaseBase, 0)
    def ChangeWeaponSkin(self, skin_id):
        try: return self._ChangeWeaponSkin(skin_id)
        except: pass

    @HOOK(WeaponCaseBase, 0)
    def ChangeWeaponGuise(self, guise_id, guise_item_id=None):
        try:
            result = self._ChangeWeaponGuise(guise_id, guise_item_id)
            try:
                self.RefreshGuiseSkinAnimPoseForHand()
                self.RefreshGuiseSkinAnimPoseForWeapon()
                self.RefreshGuiseEffect()
                self.RefreshGuiseOverlayIdlePose()
            except: pass
            return result
        except: pass
    
    @HOOK(WeaponCaseBase, 0)
    def GetMeleeCaseDlcId(self):
        if __State.sync_attrs.get('bSkinHack'):
            try:
                dlcs = self.GetMeleeCaseDlcids()
                return dlcs[0] if dlcs else self._GetMeleeCaseDlcId()
            except: pass
        return self._GetMeleeCaseDlcId()    

    @HOOK(MeleeCase, 0)
    def GetMeleeCaseDlcId(self):
        if __State.sync_attrs.get('bSkinHack'):
            try:
                dlcs = self.GetMeleeCaseDlcids()
                return dlcs[0] if dlcs else self._GetMeleeCaseDlcId()
            except: pass
        return self._GetMeleeCaseDlcId()
        
    @HOOK(GunSmithDiyWindow, 0)
    def ChangeGunGuise(self, *args, **kwargs):
        skin_lists = list(args)
        print(_skinselected)
        if _skinselected is not None:
            skin_lists[0] = _skinselected
            print("updated skin:", args[0], "uid:", args[1])
        return self._ChangeGunGuise(*skin_lists, **kwargs)


    # ==========================================
    # HERO SKIN (LOBBY + IN-GAME) + LOBBY WEAPON SKIN
    # ==========================================
    # herosel: {"<hero_id>": <skin_item_id>, "current_hero": <hero_id>}
    #
    # Full hook chain (each block has its own try/except so one failure ≠ all fail):
    #  1. HallMMgr.AddTeammate          — lobby: topmost arm_clothes intercept
    #  2. HallMMgr._CreateDoll          — lobby: spawn-time override
    #  3. HallMMgr.OnAvatarArmClothesChanged — lobby: server re-sync
    #  4. PlayerAvatar.GetActualArmSkinItemId / GetCurArmSkinItemId
    #                                   — lobby local player: skin query override
    #  5. Doll / DollLike / DollModelComponent / HallModelComponent ChangeArmClothes
    #     + SetArmClothes               — lobby: entity-level intercept (each separate)
    #  6. PlayerCombatAvatar._on_set_arm_clothes (combat_avatar, ALREADY imported)
    #                                   — in-game: arm_clothes property setter
    #
    # arm_clothes value == hero skin_item_id (0 = no premium skin).
    # GetHeroId() on doll gives hero_id even when arm_clothes==0.
    # Skin selection: uses herosel file; randomizes when no user selection.

    _herosel       = {}
    _herosel_mtime = 0.0

    def _load_herosel():
        nonlocal _herosel, _herosel_mtime
        path = "/data/user/0/com.ryukobs.app/cache/herosel"
        try:
            mtime = os.stat(path).st_mtime
            if mtime != _herosel_mtime:
                with open(path, "r") as _hf:
                    _herosel = json.loads(_hf.read())
                _herosel_mtime = mtime
        except Exception:
            pass

    def _pick_hero_skin(hero_id):
        """Return a forced arm_clothes skin_item_id for hero_id.
        Respects herosel file; randomizes from full list when no selection."""
        if hero_id is None:
            return None
        try:
            hero_id = int(hero_id)
        except Exception:
            return None
        hero_data = HERO.get(hero_id)
        if not hero_data or len(hero_data) < 2:
            return None
        skin_ids = hero_data[1:]          # all skin item IDs for this hero
        sel = _herosel.get(str(hero_id))
        if sel:
            try:
                sel_int = int(sel)
                if sel_int in skin_ids:
                    return sel_int
            except Exception:
                pass
        # No valid user selection → pick randomly for variety
        return random.choice(skin_ids)

    def _resolve_hero_id(self_entity, arm_clothes_val, extra=None):
        """Best-effort hero_id. Priority: GetHeroId() > extra dict >
        HERO_REVERSE lookup > herosel current_hero."""
        # 1. Entity may expose GetHeroId() (always works once doll is init'd)
        if self_entity is not None:
            try:
                hid = self_entity.GetHeroId()
                if hid:
                    return int(hid)
            except Exception:
                pass
        # 2. extra dict passed from AddTeammate / _CreateDoll
        if extra and isinstance(extra, dict):
            for k in ('hero_id', 'heroId', 'hero'):
                hid = extra.get(k)
                if hid:
                    try: return int(hid)
                    except Exception: pass
        # 3. Reverse-lookup (arm_clothes IS a premium skin_item_id)
        hid = _HERO_REVERSE.get(arm_clothes_val)
        if hid:
            return int(hid)
        # 4. Companion app writes "current_hero" key
        hid = _herosel.get('current_hero')
        if hid:
            try: return int(hid)
            except Exception: pass
        return None

    def _pick_wep_skin(equip_id):
        """Return guise skin_id for equip_id, or None if not in WEP."""
        wep_data = WEP.get(int(equip_id))
        if not wep_data or len(wep_data) < 2:
            return None
        skin_ids = wep_data[1:]
        _load_skinsel()
        sel = _skinsel.get(str(int(equip_id)))
        if sel and sel in skin_ids:
            return sel
        return random.choice(skin_ids)

    # ================================================================
    # BLOCK A: HallModelManager — AddTeammate (PRIMARY lobby intercept),
    #          _CreateDoll, OnAvatarArmClothesChanged
    # This is the TOPMOST hook in the lobby doll creation chain.
    # arm_clothes from the server passes through here first.
    # ================================================================
    try:
        from gclient.gamesystem.models.hall_teammate_model_manager import HallModelManager as HallMMgr

        @HOOK(HallMMgr, False)
        def AddTeammate(self, player_id, arm_clothes, arm_low_level_skin,
                        index, total_num, gender=1, face=None, extra=None):
            if __State.sync_attrs.get('bHeroSkinHack'):
                try:
                    _load_herosel()
                    hero_id = _resolve_hero_id(None, arm_clothes, extra)
                    forced = _pick_hero_skin(hero_id)
                    if forced:
                        print(f"[HERO] AddTeammate arm={arm_clothes}→{forced}"
                              f" hero={hero_id} pid={player_id}")
                        arm_clothes = forced
                        arm_low_level_skin = 0
                    else:
                        print(f"[HERO] AddTeammate arm={arm_clothes} "
                              f"extra={extra} NO_HERO_ID")
                except Exception as _e:
                    print(f"[HERO] AddTeammate err: {_e}")
            return self._AddTeammate(player_id, arm_clothes, arm_low_level_skin,
                                     index, total_num, gender, face, extra)

        @HOOK(HallMMgr, False)
        def _CreateDoll(self, player_id, target_index, arm_clothes,
                        arm_low_level_skin, pos_and_yaw, gender=1,
                        is_main_npc=False, extra=None):
            if __State.sync_attrs.get('bHeroSkinHack'):
                try:
                    _load_herosel()
                    hero_id = _resolve_hero_id(None, arm_clothes, extra)
                    forced = _pick_hero_skin(hero_id)
                    if forced:
                        print(f"[HERO] _CreateDoll arm={arm_clothes}→{forced}"
                              f" hero={hero_id} main={is_main_npc}")
                        arm_clothes = forced
                        arm_low_level_skin = 0
                except Exception as _e:
                    print(f"[HERO] _CreateDoll err: {_e}")
            return self.__CreateDoll(player_id, target_index, arm_clothes,
                                     arm_low_level_skin, pos_and_yaw, gender,
                                     is_main_npc, extra)

        @HOOK(HallMMgr, False)
        def OnAvatarArmClothesChanged(self, key):
            if __State.sync_attrs.get('bHeroSkinHack'):
                try:
                    _load_herosel()
                    npc = (getattr(self, '_main_npc', None)
                           or getattr(self, 'main_npc', None))
                    if npc and hasattr(npc, 'ChangeArmClothes'):
                        cur = getattr(npc, 'arm_clothes', None)
                        hero_id = _resolve_hero_id(npc, cur)
                        forced = _pick_hero_skin(hero_id)
                        if forced and forced != cur:
                            npc.ChangeArmClothes(forced)
                            print(f"[HERO] OnArmChanged npc →{forced}")
                            return
                except Exception as _e:
                    print(f"[HERO] OnArmChanged err: {_e}")
            return self._OnAvatarArmClothesChanged(key)

        print("[HERO SKIN] HallMMgr hooks OK")
    except Exception as _e:
        print(f"[HERO SKIN] HallMMgr hooks FAILED: {_e}")

    # ================================================================
    # BLOCK B: Framework PlayerAvatar — GetActualArmSkinItemId /
    #          GetCurArmSkinItemId (the methods the lobby consults to
    #          build arm_clothes for the LOCAL player's doll).
    # ================================================================
    try:
        from gclient.framework.entities.avatar import PlayerAvatar as _FwAvatar

        @HOOK(_FwAvatar, False)
        def GetActualArmSkinItemId(self, hero_id):
            result = self._GetActualArmSkinItemId(hero_id)
            if __State.sync_attrs.get('bHeroSkinHack'):
                try:
                    _load_herosel()
                    forced = _pick_hero_skin(hero_id)
                    if forced:
                        print(f"[HERO] GetActualArmSkinItemId "
                              f"hero={hero_id} {result}→{forced}")
                        return forced
                except Exception as _e:
                    print(f"[HERO] GetActualArmSkinItemId err: {_e}")
            return result

        @HOOK(_FwAvatar, False)
        def GetCurArmSkinItemId(self, hero_id):
            result = self._GetCurArmSkinItemId(hero_id)
            if __State.sync_attrs.get('bHeroSkinHack'):
                try:
                    _load_herosel()
                    forced = _pick_hero_skin(hero_id)
                    if forced:
                        return forced
                except Exception:
                    pass
            return result

        print("[HERO SKIN] PlayerAvatar skin-ID hooks OK")
    except Exception as _e:
        print(f"[HERO SKIN] PlayerAvatar hooks FAILED: {_e}")

    # ================================================================
    # BLOCK C: Doll entity ChangeArmClothes / SetArmClothes
    # Each class is imported and hooked in its own sub-try so one
    # missing class does not break the others.
    # ================================================================
    def _hero_override_arm(self_doll, arm_clothes):
        """Override arm_clothes on any doll instance. Returns new value."""
        _load_herosel()
        hero_id = _resolve_hero_id(self_doll, arm_clothes)
        forced = _pick_hero_skin(hero_id)
        if forced and forced != arm_clothes:
            print(f"[HERO DOLL] {type(self_doll).__name__} "
                  f"hero={hero_id} {arm_clothes}→{forced}")
            return forced
        if hero_id is None:
            print(f"[HERO DOLL] {type(self_doll).__name__} "
                  f"arm={arm_clothes} hero=UNKNOWN (check herosel/HERO dict)")
        return arm_clothes

    try:
        import gclient.gamesystem.entities.hall_doll as _hd

        # --- Doll ---
        try:
            _Doll = _hd.Doll

            @HOOK(_Doll, False)
            def ChangeArmClothes(self, arm_clothes):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] Doll.ChangeArmClothes err:{_e}")
                return self._ChangeArmClothes(arm_clothes)

            @HOOK(_Doll, False)
            def SetArmClothes(self, arm_clothes, refresh_dlc=True,
                              arm_low_level_skin=None):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] Doll.SetArmClothes err:{_e}")
                return self._SetArmClothes(arm_clothes,
                                           refresh_dlc=refresh_dlc,
                                           arm_low_level_skin=arm_low_level_skin)

            print("[HERO SKIN] Doll hooks OK")
        except Exception as _e:
            print(f"[HERO SKIN] Doll hooks FAILED: {_e}")

        # --- DollLike ---
        try:
            _DollLike = _hd.DollLike

            @HOOK(_DollLike, False)
            def ChangeArmClothes(self, arm_clothes):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] DollLike.ChangeArmClothes err:{_e}")
                return self._ChangeArmClothes(arm_clothes)

            @HOOK(_DollLike, False)
            def SetArmClothes(self, arm_clothes, refresh_dlc=True,
                              arm_low_level_skin=None):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] DollLike.SetArmClothes err:{_e}")
                return self._SetArmClothes(arm_clothes,
                                           refresh_dlc=refresh_dlc,
                                           arm_low_level_skin=arm_low_level_skin)

            print("[HERO SKIN] DollLike hooks OK")
        except Exception as _e:
            print(f"[HERO SKIN] DollLike hooks FAILED: {_e}")

        # --- DollModelComponent ---
        try:
            _DollMC = _hd.DollModelComponent

            @HOOK(_DollMC, False)
            def ChangeArmClothes(self, arm_clothes):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] DollModelComp.ChangeArmClothes err:{_e}")
                return self._ChangeArmClothes(arm_clothes)

            @HOOK(_DollMC, False)
            def SetArmClothes(self, arm_clothes, refresh_dlc=True,
                              arm_low_level_skin=None):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] DollModelComp.SetArmClothes err:{_e}")
                return self._SetArmClothes(arm_clothes,
                                           refresh_dlc=refresh_dlc,
                                           arm_low_level_skin=arm_low_level_skin)

            print("[HERO SKIN] DollModelComponent hooks OK")
        except Exception as _e:
            print(f"[HERO SKIN] DollModelComponent hooks FAILED: {_e}")

        # --- HallModelComponent ---
        try:
            _HallMC = _hd.HallModelComponent

            @HOOK(_HallMC, False)
            def ChangeArmClothes(self, arm_clothes):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] HallModelComp.ChangeArmClothes err:{_e}")
                return self._ChangeArmClothes(arm_clothes)

            @HOOK(_HallMC, False)
            def SetArmClothes(self, arm_clothes, refresh_dlc=True,
                              arm_low_level_skin=None):
                if __State.sync_attrs.get('bHeroSkinHack'):
                    try: arm_clothes = _hero_override_arm(self, arm_clothes)
                    except Exception as _e:
                        print(f"[HERO] HallModelComp.SetArmClothes err:{_e}")
                return self._SetArmClothes(arm_clothes,
                                           refresh_dlc=refresh_dlc,
                                           arm_low_level_skin=arm_low_level_skin)

            print("[HERO SKIN] HallModelComponent hooks OK")
        except Exception as _e:
            print(f"[HERO SKIN] HallModelComponent hooks FAILED: {_e}")

    except Exception as _e:
        print(f"[HERO SKIN] hall_doll import FAILED: {_e}")

    # ================================================================
    # BLOCK D: In-game — PlayerCombatAvatar._on_set_arm_clothes
    # Import explicitly here (do NOT rely on the top-level name which
    # may be shadowed by a local cimp_combat_unit import elsewhere).
    # This fires whenever the server assigns arm_clothes on the entity.
    # Setting self.arm_clothes = forced triggers a second call; the
    # guard `cur != forced` prevents infinite recursion.
    # ================================================================
    try:
        from gclient.gameplay.logic_base.entities.combat_avatar import (
            PlayerCombatAvatar as _PCAIngame
        )

        @HOOK(_PCAIngame, False)
        def _on_set_arm_clothes(self, old):
            if __State.sync_attrs.get('bHeroSkinHack'):
                try:
                    _load_herosel()
                    cur = getattr(self, 'arm_clothes', None)
                    hero_id = _resolve_hero_id(self, cur)
                    forced = _pick_hero_skin(hero_id)
                    if forced and cur != forced:
                        print(f"[HERO INGAME] {cur}→{forced} hero={hero_id}")
                        self.arm_clothes = forced
                        return   # second call (cur==forced) falls through
                except Exception as _e:
                    print(f"[HERO INGAME] _on_set_arm_clothes err: {_e}")
            return self.__on_set_arm_clothes(old)

        print("[HERO SKIN] PlayerCombatAvatar._on_set_arm_clothes hook OK")
    except Exception as _e:
        print(f"[HERO SKIN] PlayerCombatAvatar hook FAILED: {_e}")

    # ================================================================
    # BLOCK E: Lobby weapon skin — Doll.AddWeaponByEquipId / AddWeaponForDoll
    # ================================================================
    try:
        from gclient.gamesystem.entities.hall_doll import Doll as _DollWep

        @HOOK(_DollWep, False)
        def AddWeaponByEquipId(self, equip_id=None, skin_id=None,
                               guise_id=None, part_slots=None,
                               principle_role=False, extra=None):
            if __State.sync_attrs.get('bSkinHack') and equip_id is not None:
                try:
                    sel = _pick_wep_skin(equip_id)
                    if sel is not None:
                        guise_id = sel
                        print(f"[WEP LOBBY] AddWeaponByEquipId {equip_id}→{guise_id}")
                except Exception as _e:
                    print(f"[WEP LOBBY] AddWeaponByEquipId err: {_e}")
            return self._AddWeaponByEquipId(equip_id=equip_id, skin_id=skin_id,
                                            guise_id=guise_id, part_slots=part_slots,
                                            principle_role=principle_role, extra=extra)

        @HOOK(_DollWep, False)
        def AddWeaponForDoll(self, equip_id=None, skin_id=None,
                             guise_id=None, part_slots=None, extra=None):
            if __State.sync_attrs.get('bSkinHack') and equip_id is not None:
                try:
                    sel = _pick_wep_skin(equip_id)
                    if sel is not None:
                        guise_id = sel
                        print(f"[WEP LOBBY] AddWeaponForDoll {equip_id}→{guise_id}")
                except Exception as _e:
                    print(f"[WEP LOBBY] AddWeaponForDoll err: {_e}")
            return self._AddWeaponForDoll(equip_id=equip_id, skin_id=skin_id,
                                          guise_id=guise_id, part_slots=part_slots,
                                          extra=extra)

        print("[HERO SKIN] Lobby weapon skin hooks OK")
    except Exception as _e:
        print(f"[HERO SKIN] Lobby weapon skin hooks FAILED: {_e}")


    # ================================================================
    # BLOCK F: Weapon skin kill broadcast
    #
    # Three hook layers so the premium kill broadcast fires with our
    # forced weapon skin even when the server doesn't think the player
    # owns a premium skin:
    #
    #  F1. WeaponCase.CheckIsBestSkin → always True
    #      (call-site sets is_best_skin=True before calling PlayDieActionAnim)
    #  F2. WeaponCase.ChangeWeaponGuise / WeaponCaseBase.ChangeWeaponGuise
    #      → override guise_id so the weapon model + guise_proto use
    #        our forced skin (same skin shown in death/kill broadcast)
    #  F3. AvatarModel + PlayerAvatarModel .PlayDieActionAnim /
    #      .PlayKillTeamAnim → force is_best_skin=True as a final
    #      safety net (in case CheckIsBestSkin is evaluated elsewhere)
    #  F4. GetKillHudConfigForGameplay module-level function patch
    #      → intercept guise_item_id → map to our forced skin
    #
    # _WEP_GUISE_REV is a lazy reverse of WEP: {guise_id: equip_id}
    # built first time a hook fires (by which time WEP is populated).
    # ================================================================

    _WEP_GUISE_REV = {}

    def _ensure_wep_guise_rev():
        nonlocal _WEP_GUISE_REV
        if not _WEP_GUISE_REV and WEP:
            _WEP_GUISE_REV = {
                gid: eid
                for eid, data in WEP.items()
                if len(data) >= 2
                for gid in data[1:]
            }

    def _get_wep_equip_id(self_case, cur_guise_id):
        """Try every known attribute to get the equip_id from a WeaponCase."""
        for attr in ('item_id', 'equip_id', 'gun_id', 'template_id', 'weapon_id'):
            v = getattr(self_case, attr, None)
            if v and WEP.get(int(v)):
                return int(v)
        # fallback: reverse lookup from current guise_id
        _ensure_wep_guise_rev()
        return _WEP_GUISE_REV.get(cur_guise_id)

    # ---- F1 + F2: WeaponCase ----------------------------------------
    try:
        from gclient.gameplay.logic_base.equips.weapon_case import (
            WeaponCase as _WC
        )

        @HOOK(_WC, False)
        def CheckIsBestSkin(self):
            if __State.sync_attrs.get('bSkinHack'):
                return True
            return self._CheckIsBestSkin()

        @HOOK(_WC, False)
        def ChangeWeaponGuise(self, guise_id, data_changed=True,
                              need_callback=True, guise_item_id=None,
                              clear_anim=True):
            if __State.sync_attrs.get('bSkinHack'):
                try:
                    equip_id = _get_wep_equip_id(self, guise_id)
                    if equip_id:
                        sel = _pick_wep_skin(equip_id)
                        if sel and sel != guise_id:
                            print(f"[WEP KILL] WeaponCase.ChangeWeaponGuise"
                                  f" {guise_id}→{sel} equip={equip_id}")
                            guise_id = sel
                            guise_item_id = sel
                except Exception as _e:
                    print(f"[WEP KILL] WeaponCase.ChangeWeaponGuise err: {_e}")
            return self._ChangeWeaponGuise(guise_id,
                                           data_changed=data_changed,
                                           need_callback=need_callback,
                                           guise_item_id=guise_item_id,
                                           clear_anim=clear_anim)

        print("[WEP KILL] WeaponCase hooks OK")
    except Exception as _e:
        print(f"[WEP KILL] WeaponCase hooks FAILED: {_e}")

    # ---- F2b: WeaponCaseBase ----------------------------------------
    try:
        from gclient.gameplay.logic_base.equips.weapon_case_base import (
            WeaponCaseBase as _WCB
        )

        @HOOK(_WCB, False)
        def ChangeWeaponGuise(self, guise_id, guise_item_id=None):
            if __State.sync_attrs.get('bSkinHack'):
                try:
                    equip_id = _get_wep_equip_id(self, guise_id)
                    if equip_id:
                        sel = _pick_wep_skin(equip_id)
                        if sel and sel != guise_id:
                            print(f"[WEP KILL] WeaponCaseBase.ChangeWeaponGuise"
                                  f" {guise_id}→{sel}")
                            guise_id = sel
                            guise_item_id = sel
                except Exception as _e:
                    print(f"[WEP KILL] WeaponCaseBase.ChangeWeaponGuise err: {_e}")
            return self._ChangeWeaponGuise(guise_id, guise_item_id=guise_item_id)

        print("[WEP KILL] WeaponCaseBase hook OK")
    except Exception as _e:
        print(f"[WEP KILL] WeaponCaseBase hook FAILED: {_e}")

    # ---- F3: PlayDieActionAnim / PlayKillTeamAnim -------------------
    try:
        from gclient.gameplay.logic_base.entities.combatavatarmembers.cimp_model import (
            AvatarModel as _AvatarModel,
            PlayerAvatarModel as _PlayerAvatarModel,
        )

        def _make_die_hook(cls, method_name):
            orig_name = f"_{method_name}"

            def _hooked(self, final_kill_info, guise_proto, is_best_skin):
                if __State.sync_attrs.get('bSkinHack'):
                    is_best_skin = True
                return getattr(self, orig_name)(
                    final_kill_info, guise_proto, is_best_skin)

            _hooked.__name__ = method_name
            return _hooked

        for _cls in (_AvatarModel, _PlayerAvatarModel):
            for _mname in ('PlayDieActionAnim', 'PlayKillTeamAnim'):
                try:
                    HOOK(_cls, False)(_make_die_hook(_cls, _mname))
                except Exception as _me:
                    print(f"[WEP KILL] {_cls.__name__}.{_mname} hook err: {_me}")

        print("[WEP KILL] PlayDieActionAnim / PlayKillTeamAnim hooks OK")
    except Exception as _e:
        print(f"[WEP KILL] cimp_model hooks FAILED: {_e}")

    # ---- F4: GetKillHudConfigForGameplay (module function) ----------
    try:
        import gclient.gameplay.uicomponents.hud_killrecord_comp as _hkrc_mod
        _orig_kill_hud_cfg = _hkrc_mod.GetKillHudConfigForGameplay

        def _patched_kill_hud_cfg(guise_item_id):
            if __State.sync_attrs.get('bSkinHack') and guise_item_id:
                try:
                    _ensure_wep_guise_rev()
                    equip_id = _WEP_GUISE_REV.get(int(guise_item_id))
                    if equip_id:
                        sel = _pick_wep_skin(equip_id)
                        if sel:
                            print(f"[WEP KILL] GetKillHudConfig "
                                  f"{guise_item_id}→{sel}")
                            guise_item_id = sel
                except Exception as _e:
                    print(f"[WEP KILL] GetKillHudConfig err: {_e}")
            return _orig_kill_hud_cfg(guise_item_id)

        _hkrc_mod.GetKillHudConfigForGameplay = _patched_kill_hud_cfg
        print("[WEP KILL] GetKillHudConfigForGameplay patched OK")
    except Exception as _e:
        print(f"[WEP KILL] GetKillHudConfigForGameplay patch FAILED: {_e}")


    # ==========================================
    # PERFORMANCE UTIL - MAXIMIZE FPS TO 144
    # ==========================================
    try:
        from gclient.framework.util.performance_util import PerformanceUtil
        from gclient.client_env import ClientEnv
        
        @HOOK(ClientEnv, 0)
        def SetFrameLimit(self, limit):
            try:
                if __State.sync_attrs.get('bUnlockFps', True):
                    target_fps = __State.sync_attrs.get('iMaxFPS', 144)
                    if limit != target_fps:
                        print(f"[FPS] Override from {limit} to {target_fps}")
                    return self._SetFrameLimit(target_fps)
            except Exception:
                pass
            return self._SetFrameLimit(limit)

        @HOOK(PerformanceUtil, 0)
        def QueryMaxFrameLimit(self, *a, **k):
            try:
                if __State.sync_attrs.get('bUnlockFps', True):
                    target_fps = __State.sync_attrs.get('iMaxFPS', 144)
                    return target_fps
            except Exception:
                pass
            return self._QueryMaxFrameLimit(*a, **k) if hasattr(self, '_QueryMaxFrameLimit') else 144

        @HOOK(PerformanceUtil, 0)
        def _CalcAndroidPerformanceLevel(self, gpu_info):
            try:
                if __State.sync_attrs.get('bUnlockFps', True):
                    return 10  # Max performance level
            except Exception:
                pass
            return self._CalcAndroidPerformanceLevel(gpu_info)

        @HOOK(PerformanceUtil, 0)
        def GetCfgFrameLimit(self):
            try:
                if __State.sync_attrs.get('bUnlockFps', True):
                    return __State.sync_attrs.get('iMaxFPS', 144)
            except Exception:
                pass
            return self._GetCfgFrameLimit() if hasattr(self, '_GetCfgFrameLimit') else 144

        @HOOK(PerformanceUtil, 0)
        def GetRecommendFrameLimit(self, *args, **kwargs):
            try:
                if __State.sync_attrs.get('bUnlockFps', True):
                    return __State.sync_attrs.get('iMaxFPS', 144)
            except Exception:
                pass
            return self._GetRecommendFrameLimit(*args, **kwargs)

        @HOOK(PerformanceUtil, 0)
        def QueryFrameRateLevelForPlatform(self, platform):
            try:
                if __State.sync_attrs.get('bUnlockFps', True):
                    return 10
            except Exception:
                pass
            return self._QueryFrameRateLevelForPlatform(platform)

        print("[PERFORMANCE] FPS optimizer initialized to 144 FPS max!")
    except Exception as e:
        print(f"[PERFORMANCE] Init error: {e}")


        
    
    RegisterStoryUpdates()

__run_isolated_script() 
del __run_isolated_script
)srcpy").chr();

/*
if inspect_anim and str(inspect_anim).strip() != "":
                    temp_skins[target_equip_id]['with_inspect'].append(skin_id)
                el
 */               
