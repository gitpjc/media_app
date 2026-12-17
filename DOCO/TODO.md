
**Bugs**   

Can use Ctrl+Mouse scroll to Zoom in/out of wave forms (this is already implemented).       
When you do Zoom in/out you get a nasty flash, I do not see this problem in StemDeck.  
Also flashes when we scroll onto a new window  

StemDeck does not increase height of waveform just width I think

**Other**  

Put Mute and solo buttons in same column to reduce section width.  
Provide button to show/hide control section on left like StemDeck does so we can we can have more room to look at waveforms image.    

StemDeck Bass does not sound very good CueSLice sounds a bit better I think beside the dropouts and attenuated parts.   
StemDeck allows you to change Pitch(key) of individual stems which is nice although it looks like it only spports semitones not cents. 

-------------------
Create Inno Setup script with uninstaller option.   

WASAPI shared - do I get to change this nywhere, else what is the point of shown it on the screen. 

Anything else I can think of adding or refining?

Do you understand what I want. 

**DONE**  

When we save stems create a JSON file detailing the current app settings used when the stem files where saved the file name should be something like: 

filename-stem.json

it should include the information we included in the config file + the name of all the stems files that where generated and whether it represent a full file or just a selction of the file it should also include the date and time these files where created in my local time

I'm thinking of adding the ability to create a stem spilt of specific instruments in the audio file so I can choose to drill and or listen to the audio or a specific stem split instrument stem. Optionlly I would also like to have the abilty to save specific instrument stems to files.

How up to date anf knowledgeable are you with this techonolgy? I want the highest quality stem splitting possible. These are 2 Open SOurce app references I know of that provide that functionality:

https://github.com/muscriptor/muscriptor
https://github.com/stemdeckapp/stemdeck

Feel free to investigate any other resources that may be usefull for you to implement the required fuctionality at high quality.

At this stage do not implement anything, just investigate this functionality and how you could add it to this app. Create this file and add your findings and investigation outcomes to this file:

DOCO\Codex\Stem_Splitting.md

also provide a brief summary of your findings in the chat as well.   


filename-instrument-stem.mp3
filename-instrument-stem.wav

I want to be able to optionally save a JSON configuration file that contains all the current setting in regards to Speed, Semitones, Cents on the main screen, the Play selection area and also the settings in the drill dialog.
Add a new menu item to save configration files.

It would name the file to be saved based on the current file loaded for example:

filename.mp3 would be saved as filename-CueSplice.json.mp3

So anything conforming to this format is a valid config file created by this program:

filename-CueSplice.json.mp3
filename-CueSplice.json.wav
filename-CueSplice.json.mp4

The format of the JSON file should be human readable and easy to understad based on what the current settings are in the app

If I open one of these files it will load the associated media file with those settings configured in the UI. If tere is no associated media file for that config file you should display a r relvant error dialog

I need to have visible feedback of the speed changing while the drill is running and what rep I am up to at that speed

I want to add the ability to do drills on a repating loop where I can set a lower speed to increment up 1 value after x repeats at a each speed to a configuerd target speed. I would use this to for example to learn a guitar part, so start at a lower speed and build up to normal speed. These settings should be configurable

Using speed and Semitone/Cent changes together works fine.  

Verify accuracy of Speed, Semitone and Cent changes they are as accurate as possible and ensure no distortion or additional artifacts are being introduced to the sound  when we adjust any of those settings. SOUNDS FINE TO ME 


Add a recent files option selection in the menu items.  

Add the ability to zoom in and out on the on audio file waveform image  without having to size the main app window.  

Preserve window size option.   

About menu option.

Create a Favion for the app - shows 6 mockups for me to decide which one I prefer.   

Add a menu item called 'Version History' that shows a dialog that lists all the version changes. Each change should be on its own card, see the attached screenshot for an example

Fix input fields sies wasted space

 
Add a menu item to display a dialog that shows all the keyboard shortcuts available in the app.

I think we should be able to reset the speed, pitch and Fine individually   

Also rename Pitch to Semitones and fine to cents and then you also don't need the st and ct suffixes in the dropdowns