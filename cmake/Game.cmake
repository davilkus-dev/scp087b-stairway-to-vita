# Package identity. Read by CMakeLists.txt and baked into param.sfo and dg_owner.txt.
#
# VITA_TITLEID and GAME_OWNER identify *this* game on the console. Never change them for normal
# updates: tools/deploy.py refuses to touch an installed app whose dg_owner.txt does not match,
# and a new Title ID installs as a separate bubble.
#
# DAVG00087 is a self-assigned homebrew ID (not registered anywhere). Format: 9 characters,
# uppercase A-Z/0-9; by convention 4 letters + 5 digits.
set(VITA_TITLEID "DAVG00087")
# NN.NN. Bump for releases; it changes param.sfo, so the next deploy stages a VPK install.
set(VITA_VERSION "00.01")
set(GAME_OWNER "5c88b861-bcb6-4d44-bb2e-aa50f95851a0")

# Titles (param.sfo). TITLE is the full name (LiveArea, system info, max 127 bytes UTF-8);
# STITLE is the short name under the home-screen bubble (max 51 bytes UTF-8).
# The _RU variants are written as TITLE_08 / STITLE_08 (8 = SCE_SYSTEM_PARAM_LANG_RUSSIAN) and
# are shown when the console language is Russian.
set(VITA_APP_NAME "SCP-087-B Extended Edition")
set(VITA_SHORT_TITLE "SCP-087-B")
set(VITA_APP_NAME_RU "SCP-087-B Расширенное издание")
set(VITA_SHORT_TITLE_RU "SCP-087-B")

# LiveArea credits/text live in sce_sys/livearea/contents/template.xml.
