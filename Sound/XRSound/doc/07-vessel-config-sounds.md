# Adding Custom Sounds to a Vessel via a Config File

There are two ways to define custom sounds and/or voice callouts to an existing vessel. The first is to use the XRSound C++ API and make XRSound calls from the vessel's source code. This allows you full access to all XRSound's features, but also requires you to have access to the vessel's source code.

The second way is to create or edit an `$ORBITER_ROOT\XRSound\XRSound-<className>.cfg` file for the vessel's class in Orbiter. In addition to defining (or "overriding") any default sounds defined in `XRSound.cfg`, you can also define new sounds for any of the vessel's animations (for example, a nosecone opening or closing), as well as define one custom engine sound (for example, SCRAMJETS on the default DeltaGlider-S). XRSound includes custom `.cfg` files for each of Orbiter's default vessels. For example, the DeltaGlider-S's Orbiter class name is "DG-S", and so its custom `XRSound.cfg` file is named `XRSound-DG-S.cfg`.

*Note: if a vessel's Orbiter class name contains any characters that are invalid filename characters (e.g., "/"), they will be converted to underscores. For example, a vessel class named* `Foo/BarClass` *becomes* `Foo_BarClass`*, so its XRSound config file would be* `XRSound-Foo_BarClass.cfg`*.*

Here is how you would typically go about adding some new sounds to an existing vessel via its XRSound config file:

1. Edit `$ORBITER_ROOT\XRSound\XRSound.cfg` and make these edits:

   ```ini
   EnableVerboseLogging = 1
   LogVesselAnimations = 1
   LogThrusterData = 1
   ```

   Note: These settings should only be enabled temporarily while you are doing your XRSound development, because having that extra logging enabled can greatly increase the rate at which the `$ORBITER_ROOT\XRSound.log` file grows!

2. Run Orbiter and launch a scenario with the vessel whose sounds you want to customize.

3. Activate the vessel animation you want to define sounds for (for example, deploy the landing gear with the "G" key).

4. Look in `XRSound.log` for lines like this:

   ```text
   [GL-01]   >> LogVesselAnimations: [DeltaGlider][animation ID = 7, state = Moving]
   ```

   That line shows that the landing gear animation for the vessel named `GL-01` with Orbiter vessel class `DeltaGlider` has the Orbiter-assigned animation ID of `7`.

5. Since the vessel class is `DeltaGlider`, the file you need to edit to assign custom sounds to it is `$ORBITER_ROOT\XRSound\XRSound-DeltaGlider.cfg`. Open that file in your favorite text editor. (If the file does not exist yet, copy an existing vessel's cfg file as a template and then delete any existing settings in it before defining new ones.)

6. Add or edit sounds for the animation events for the animation ID you are interested in (e.g., ID 7 for the DeltaGlider's landing gear). Refer to the comments in `$ORBITER_ROOT\XRSound\XRSound-DeltaGlider.cfg` for details about when each custom animation sound and/or thruster sound plays.

7. Don't forget to reset your logging settings back to zero in `$ORBITER_ROOT\XRSound\XRSound.cfg` once you are done adding and debugging your sounds:

   ```ini
   EnableVerboseLogging = 0
   LogVesselAnimations = 0
   LogThrusterData = 0
   ```
