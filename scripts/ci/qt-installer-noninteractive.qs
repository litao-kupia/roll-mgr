// Unattended install of the Qt 5.4.2 offline installer (Qt Installer Framework 2.x).
// Usage: qt-opensource-windows-x86-mingw491_opengl-5.4.2.exe --script qt-installer-noninteractive.qs
var targetDir = installer.environmentVariable("QT_INSTALL_DIR") || "C:\\Qt\\Qt5.4.2";

function Controller() {
    installer.autoRejectMessageBoxes();
    installer.setMessageBoxAutomaticAnswer("OverwriteTargetDirectory", QMessageBox.Yes);
    installer.installationFinished.connect(function() {
        gui.clickButton(buttons.NextButton);
    });
}

Controller.prototype.WelcomePageCallback = function() {
    gui.clickButton(buttons.NextButton, 3000);
}

Controller.prototype.CredentialsPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.IntroductionPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.TargetDirectoryPageCallback = function() {
    gui.currentPageWidget().TargetDirectoryLineEdit.setText(targetDir);
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.ComponentSelectionPageCallback = function() {
    // keep the default selection (Qt 5.4 for MinGW 4.9.1 + the MinGW 4.9.1 toolchain)
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.LicenseAgreementPageCallback = function() {
    gui.currentPageWidget().AcceptLicenseRadioButton.setChecked(true);
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.StartMenuDirectoryPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.ReadyForInstallationPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.FinishedPageCallback = function() {
    var form = gui.currentPageWidget().LaunchQtCreatorCheckBoxForm;
    if (form && form.launchQtCreatorCheckBox)
        form.launchQtCreatorCheckBox.checked = false;
    gui.clickButton(buttons.FinishButton);
}
