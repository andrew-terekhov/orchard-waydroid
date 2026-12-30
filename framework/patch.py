# Name window surfaces "TID:<task>#<package>/<window>", which Waydroid's hwcomposer needs for app windows.
import sys
p = sys.argv[1]; s = open(p).read()
m = s.index(".method public createSurfaceLocked()")
anchor = "    iput-object v9, p0, Lcom/android/server/wm/WindowStateAnimator;->mTitle:Ljava/lang/String;\n"
assert s.count(anchor) == 1 and s.index(anchor) > m and "TID:" not in s
A = "Ljava/lang/StringBuilder;"
app = lambda r, t: f"    invoke-virtual {{v11, {r}}}, {A}->append({t}){A}\n"
code = f"""    invoke-virtual {{v1}}, Lcom/android/server/wm/WindowState;->getTask()Lcom/android/server/wm/Task;
    move-result-object v10
    if-eqz v10, :tid_done
    new-instance v11, {A}
    const-string v12, "TID:"
    invoke-direct {{v11, v12}}, {A}-><init>(Ljava/lang/String;)V
    iget v12, v10, Lcom/android/server/wm/Task;->mTaskId:I
{app('v12', 'I')}    const-string v12, "#"
{app('v12', 'Ljava/lang/String;')}    const-string v12, "/"
    invoke-virtual {{v9, v12}}, Ljava/lang/String;->contains(Ljava/lang/CharSequence;)Z
    move-result v10
    if-nez v10, :tid_title
    iget-object v10, v3, Landroid/view/WindowManager$LayoutParams;->packageName:Ljava/lang/String;
{app('v10', 'Ljava/lang/String;')}{app('v12', 'Ljava/lang/String;')}    :tid_title
{app('v9', 'Ljava/lang/String;')}    invoke-virtual {{v11}}, {A}->toString()Ljava/lang/String;
    move-result-object v9
    :tid_done
"""
open(p, "w").write(s.replace(anchor, code + anchor))
