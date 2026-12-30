# The navigation bar's Home and Overview buttons also work on the desktop around the app windows: they set the property
# waydroid.nav, which hwcshim watches. Overview then does nothing in Android; with Android's whole screen shown it is as before.
import sys
p = sys.argv[1]; s = open(p).read()
C = "Lcom/android/launcher3/taskbar/TaskbarNavButtonController;"
P = "Landroid/os/SystemProperties;"
B = "Ljava/lang/StringBuilder;"
assert "waydroid" not in s
click = s.index(".method public onButtonClick(ILandroid/view/View;)V")
end = s.index(".end method", click)
body = s[click:end]
def put(anchor, code):
    global body
    assert body.count(anchor) == 1, anchor
    body = body.replace(anchor, code + anchor)
put(f"    invoke-virtual {{p0}}, {C}->navigateToOverview()V\n", f"""    const-string p1, "overview"
    invoke-static {{p1}}, {C}->waydroidNav(Ljava/lang/String;)Z
    move-result p1
    if-nez p1, :goto_2b
""")
put(f"    iget p0, p0, {C}->mDisplayId:I\n\n    invoke-virtual {{p1, p2, p0}}, Lcom/android/quickstep/SystemUiProxy;->onKeyEvent(II)V\n", f"""    const-string v0, "home"
    invoke-static {{v0}}, {C}->waydroidNav(Ljava/lang/String;)Z
""")
helper = f"""
.method private static waydroidNav(Ljava/lang/String;)Z
    .registers 5
    :try_start
    const-string v0, "waydroid.active_apps"
    const-string v1, "Waydroid"
    invoke-static {{v0, v1}}, {P}->get(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;
    move-result-object v0
    invoke-virtual {{v1, v0}}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v0
    if-nez v0, :android
    new-instance v0, {B}
    invoke-direct {{v0}}, {B}-><init>()V
    invoke-virtual {{v0, p0}}, {B}->append(Ljava/lang/String;){B}
    const-string v1, " "
    invoke-virtual {{v0, v1}}, {B}->append(Ljava/lang/String;){B}
    invoke-static {{}}, Landroid/os/SystemClock;->uptimeMillis()J
    move-result-wide v1
    invoke-virtual {{v0, v1, v2}}, {B}->append(J){B}
    invoke-virtual {{v0}}, {B}->toString()Ljava/lang/String;
    move-result-object v0
    const-string v1, "waydroid.nav"
    invoke-static {{v1, v0}}, {P}->set(Ljava/lang/String;Ljava/lang/String;)V
    const/4 v0, 0x1
    return v0
    :try_end
    .catch Ljava/lang/RuntimeException; {{:try_start .. :try_end}} :failed
    :failed
    move-exception v0
    const-string v1, "TaskbarNavButtonController"
    const-string v2, "waydroid.nav"
    invoke-static {{v1, v2, v0}}, Landroid/util/Log;->w(Ljava/lang/String;Ljava/lang/String;Ljava/lang/Throwable;)I
    :android
    const/4 v0, 0x0
    return v0
.end method
"""
open(p, "w").write(s[:click] + body + s[end:] + helper)
