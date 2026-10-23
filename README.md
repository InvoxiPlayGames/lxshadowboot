# lxshadowboot

A libxenon homebrew to reboot the console into a "shadowboot" image. Currently,
**this is a tool for developers,** not end users.

Work in progress, barely tested, caveat emptor.

Based off [ExShadowBoot](https://codeberg.org/hax360/ExShadowBoot) by Máté.
Uses code from [xenon-bltool](https://github.com/InvoxiPlayGames/xenon-bltool).
Greets to [ExCrypt](https://github.com/emoose/ExCrypt).

## Notice

**The Xbox 360 kernel will fail to boot or will be highly unstable if XeLL sets
the CPU to full-speed before running this.** The latest upstream builds of XeLL
Reloaded do this by default, including all builds included with "J-Runner with
Extras".

The way the 360 hypervisor sets up the CPU's power state is very incompatible
with how XeLL/libxenon do it, and puts the CPU in an unstable state after the
HV tries increasing the clocks. This often results in crashes during
INIT_VIDEO_DRIVER/INIT_AUDIO_DRIVER but even if boot succeeds, the CPU will
still not be CPU-ing properly.

If you aren't comfortable in modifying/rebuilding/reflashing XeLL, this isn't
for you yet.

## Disclaimer

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Contributing

I made this program to learn and to document in human words for humans to read
and learn from, I am aware that certain technologies could likely write more
code and do reverse engineering for you but since I am interested in learning
I would like to suggest you take the same care if you want to use this code or
contribute back.
