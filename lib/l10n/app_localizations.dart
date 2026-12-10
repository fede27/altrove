import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:intl/intl.dart' as intl;

import 'app_localizations_en.dart';
import 'app_localizations_it.dart';

// ignore_for_file: type=lint

/// Callers can lookup localized strings with an instance of AppLocalizations
/// returned by `AppLocalizations.of(context)`.
///
/// Applications need to include `AppLocalizations.delegate()` in their app's
/// `localizationDelegates` list, and the locales they support in the app's
/// `supportedLocales` list. For example:
///
/// ```dart
/// import 'l10n/app_localizations.dart';
///
/// return MaterialApp(
///   localizationsDelegates: AppLocalizations.localizationsDelegates,
///   supportedLocales: AppLocalizations.supportedLocales,
///   home: MyApplicationHome(),
/// );
/// ```
///
/// ## Update pubspec.yaml
///
/// Please make sure to update your pubspec.yaml to include the following
/// packages:
///
/// ```yaml
/// dependencies:
///   # Internationalization support.
///   flutter_localizations:
///     sdk: flutter
///   intl: any # Use the pinned version from flutter_localizations
///
///   # Rest of dependencies
/// ```
///
/// ## iOS Applications
///
/// iOS applications define key application metadata, including supported
/// locales, in an Info.plist file that is built into the application bundle.
/// To configure the locales supported by your app, you’ll need to edit this
/// file.
///
/// First, open your project’s ios/Runner.xcworkspace Xcode workspace file.
/// Then, in the Project Navigator, open the Info.plist file under the Runner
/// project’s Runner folder.
///
/// Next, select the Information Property List item, select Add Item from the
/// Editor menu, then select Localizations from the pop-up menu.
///
/// Select and expand the newly-created Localizations item then, for each
/// locale your application supports, add a new item and select the locale
/// you wish to add from the pop-up menu in the Value field. This list should
/// be consistent with the languages listed in the AppLocalizations.supportedLocales
/// property.
abstract class AppLocalizations {
  AppLocalizations(String locale)
    : localeName = intl.Intl.canonicalizedLocale(locale.toString());

  final String localeName;

  static AppLocalizations of(BuildContext context) {
    return Localizations.of<AppLocalizations>(context, AppLocalizations)!;
  }

  static const LocalizationsDelegate<AppLocalizations> delegate =
      _AppLocalizationsDelegate();

  /// A list of this localizations delegate along with the default localizations
  /// delegates.
  ///
  /// Returns a list of localizations delegates containing this delegate along with
  /// GlobalMaterialLocalizations.delegate, GlobalCupertinoLocalizations.delegate,
  /// and GlobalWidgetsLocalizations.delegate.
  ///
  /// Additional delegates can be added by appending to this list in
  /// MaterialApp. This list does not have to be used at all if a custom list
  /// of delegates is preferred or required.
  static const List<LocalizationsDelegate<dynamic>> localizationsDelegates =
      <LocalizationsDelegate<dynamic>>[
        delegate,
        GlobalMaterialLocalizations.delegate,
        GlobalCupertinoLocalizations.delegate,
        GlobalWidgetsLocalizations.delegate,
      ];

  /// A list of this localizations delegate's supported locales.
  static const List<Locale> supportedLocales = <Locale>[
    Locale('en'),
    Locale('it'),
  ];

  /// No description provided for @terminalName.
  ///
  /// In it, this message translates to:
  /// **'Terminal di nebbia'**
  String get terminalName;

  /// No description provided for @terminalSub.
  ///
  /// In it, this message translates to:
  /// **'Loop di nastro che non si incontrano mai, una città che respira sotto la pioggia.'**
  String get terminalSub;

  /// No description provided for @terminalAxis.
  ///
  /// In it, this message translates to:
  /// **'Luogo'**
  String get terminalAxis;

  /// No description provided for @terminalEndA.
  ///
  /// In it, this message translates to:
  /// **'Aeroporto all\'alba'**
  String get terminalEndA;

  /// No description provided for @terminalEndB.
  ///
  /// In it, this message translates to:
  /// **'Città al neon'**
  String get terminalEndB;

  /// No description provided for @terminalTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca un\'orbita per zittirla o riportarla.'**
  String get terminalTap;

  /// No description provided for @terminalAria.
  ///
  /// In it, this message translates to:
  /// **'Orbite dei loop di nastro attorno a una luce che respira'**
  String get terminalAria;

  /// No description provided for @terminalSlFogName.
  ///
  /// In it, this message translates to:
  /// **'Nebbia'**
  String get terminalSlFogName;

  /// No description provided for @terminalSlFogDesc.
  ///
  /// In it, this message translates to:
  /// **'attutisce e allontana'**
  String get terminalSlFogDesc;

  /// No description provided for @terminalSlRainName.
  ///
  /// In it, this message translates to:
  /// **'Pioggia'**
  String get terminalSlRainName;

  /// No description provided for @terminalSlRainDesc.
  ///
  /// In it, this message translates to:
  /// **'gocce sui vetri'**
  String get terminalSlRainDesc;

  /// No description provided for @terminalSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Umidità'**
  String get terminalSlUmidName;

  /// No description provided for @terminalSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto è grande la stanza'**
  String get terminalSlUmidDesc;

  /// No description provided for @terminalSlWindName.
  ///
  /// In it, this message translates to:
  /// **'Vento'**
  String get terminalSlWindName;

  /// No description provided for @terminalSlWindDesc.
  ///
  /// In it, this message translates to:
  /// **'desintonia, aria che passa'**
  String get terminalSlWindDesc;

  /// No description provided for @terminalSlSlowName.
  ///
  /// In it, this message translates to:
  /// **'Lentezza'**
  String get terminalSlSlowName;

  /// No description provided for @terminalSlSlowDesc.
  ///
  /// In it, this message translates to:
  /// **'velocità delle orbite'**
  String get terminalSlSlowDesc;

  /// No description provided for @terminalPreset0.
  ///
  /// In it, this message translates to:
  /// **'Alba al terminal'**
  String get terminalPreset0;

  /// No description provided for @terminalPreset1.
  ///
  /// In it, this message translates to:
  /// **'Pioggia sul distretto'**
  String get terminalPreset1;

  /// No description provided for @terminalPreset2.
  ///
  /// In it, this message translates to:
  /// **'Stanza vuota'**
  String get terminalPreset2;

  /// No description provided for @terminalPreset3.
  ///
  /// In it, this message translates to:
  /// **'Bordo della città'**
  String get terminalPreset3;

  /// No description provided for @terminalCard0.
  ///
  /// In it, this message translates to:
  /// **'Lascia che la nebbia salga di un piano.'**
  String get terminalCard0;

  /// No description provided for @terminalCard1.
  ///
  /// In it, this message translates to:
  /// **'Una finestra si apre da qualche parte. Entra aria.'**
  String get terminalCard1;

  /// No description provided for @terminalCard2.
  ///
  /// In it, this message translates to:
  /// **'Il traffico lontano si placa.'**
  String get terminalCard2;

  /// No description provided for @terminalCard3.
  ///
  /// In it, this message translates to:
  /// **'Ascolta la stanza, non la nota.'**
  String get terminalCard3;

  /// No description provided for @terminalCard4.
  ///
  /// In it, this message translates to:
  /// **'Rallenta, come chi aspetta un volo in ritardo.'**
  String get terminalCard4;

  /// No description provided for @terminalCard5.
  ///
  /// In it, this message translates to:
  /// **'Il neon trema. Lascialo fare.'**
  String get terminalCard5;

  /// No description provided for @terminalCard6.
  ///
  /// In it, this message translates to:
  /// **'Torna al terminal deserto, all\'alba.'**
  String get terminalCard6;

  /// No description provided for @terminalCard7.
  ///
  /// In it, this message translates to:
  /// **'La pioggia ha ancora qualcosa da dire.'**
  String get terminalCard7;

  /// No description provided for @terminalCard8.
  ///
  /// In it, this message translates to:
  /// **'Togli un velo.'**
  String get terminalCard8;

  /// No description provided for @terminalCard9.
  ///
  /// In it, this message translates to:
  /// **'Un\'orbita dimentica la sua nota.'**
  String get terminalCard9;

  /// No description provided for @terminalCard10.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get terminalCard10;

  /// No description provided for @terminalCard11.
  ///
  /// In it, this message translates to:
  /// **'Il vento cambia idea.'**
  String get terminalCard11;

  /// No description provided for @terminalMode0.
  ///
  /// In it, this message translates to:
  /// **'Re♭ maggiore, settima e nona'**
  String get terminalMode0;

  /// No description provided for @terminalMode1.
  ///
  /// In it, this message translates to:
  /// **'Fa minore dorico'**
  String get terminalMode1;

  /// No description provided for @terminalMode2.
  ///
  /// In it, this message translates to:
  /// **'La♭ lidio'**
  String get terminalMode2;

  /// No description provided for @terminalMode3.
  ///
  /// In it, this message translates to:
  /// **'Re minore sospeso'**
  String get terminalMode3;

  /// No description provided for @terminalMode4.
  ///
  /// In it, this message translates to:
  /// **'Mi♭ pentatonico'**
  String get terminalMode4;

  /// No description provided for @mareName.
  ///
  /// In it, this message translates to:
  /// **'Risacca di luna'**
  String get mareName;

  /// No description provided for @mareSub.
  ///
  /// In it, this message translates to:
  /// **'Boe che lampeggiano ognuna col suo respiro, onde che arrivano da un orizzonte senza fine.'**
  String get mareSub;

  /// No description provided for @mareAxis.
  ///
  /// In it, this message translates to:
  /// **'Rotta'**
  String get mareAxis;

  /// No description provided for @mareEndA.
  ///
  /// In it, this message translates to:
  /// **'Riva'**
  String get mareEndA;

  /// No description provided for @mareEndB.
  ///
  /// In it, this message translates to:
  /// **'Mare aperto'**
  String get mareEndB;

  /// No description provided for @mareTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca una boa per spegnerla o riaccenderla.'**
  String get mareTap;

  /// No description provided for @mareAria.
  ///
  /// In it, this message translates to:
  /// **'Mare notturno di linee in prospettiva con boe luminose che pulsano'**
  String get mareAria;

  /// No description provided for @mareSlWavesName.
  ///
  /// In it, this message translates to:
  /// **'Onde'**
  String get mareSlWavesName;

  /// No description provided for @mareSlWavesDesc.
  ///
  /// In it, this message translates to:
  /// **'altezza della risacca'**
  String get mareSlWavesDesc;

  /// No description provided for @mareSlLapName.
  ///
  /// In it, this message translates to:
  /// **'Sciabordio'**
  String get mareSlLapName;

  /// No description provided for @mareSlLapDesc.
  ///
  /// In it, this message translates to:
  /// **'acqua contro lo scafo'**
  String get mareSlLapDesc;

  /// No description provided for @mareSlFogName.
  ///
  /// In it, this message translates to:
  /// **'Foschia'**
  String get mareSlFogName;

  /// No description provided for @mareSlFogDesc.
  ///
  /// In it, this message translates to:
  /// **'sale sul pelo dell\'acqua'**
  String get mareSlFogDesc;

  /// No description provided for @mareSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Profondità'**
  String get mareSlUmidName;

  /// No description provided for @mareSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto è vasto il mare'**
  String get mareSlUmidDesc;

  /// No description provided for @mareSlWindName.
  ///
  /// In it, this message translates to:
  /// **'Brezza'**
  String get mareSlWindName;

  /// No description provided for @mareSlWindDesc.
  ///
  /// In it, this message translates to:
  /// **'aria salmastra, desintonia'**
  String get mareSlWindDesc;

  /// No description provided for @mareSlSlowName.
  ///
  /// In it, this message translates to:
  /// **'Lentezza'**
  String get mareSlSlowName;

  /// No description provided for @mareSlSlowDesc.
  ///
  /// In it, this message translates to:
  /// **'respiro di onde e boe'**
  String get mareSlSlowDesc;

  /// No description provided for @marePreset0.
  ///
  /// In it, this message translates to:
  /// **'Riva al crepuscolo'**
  String get marePreset0;

  /// No description provided for @marePreset1.
  ///
  /// In it, this message translates to:
  /// **'Bonaccia'**
  String get marePreset1;

  /// No description provided for @marePreset2.
  ///
  /// In it, this message translates to:
  /// **'Mare aperto'**
  String get marePreset2;

  /// No description provided for @marePreset3.
  ///
  /// In it, this message translates to:
  /// **'Burrasca lontana'**
  String get marePreset3;

  /// No description provided for @mareCard0.
  ///
  /// In it, this message translates to:
  /// **'La marea sale senza far rumore.'**
  String get mareCard0;

  /// No description provided for @mareCard1.
  ///
  /// In it, this message translates to:
  /// **'Allontanati dalla riva.'**
  String get mareCard1;

  /// No description provided for @mareCard2.
  ///
  /// In it, this message translates to:
  /// **'Torna dove i piedi toccano.'**
  String get mareCard2;

  /// No description provided for @mareCard3.
  ///
  /// In it, this message translates to:
  /// **'Il mare chiede calma.'**
  String get mareCard3;

  /// No description provided for @mareCard4.
  ///
  /// In it, this message translates to:
  /// **'Ascolta l\'acqua contro lo scafo.'**
  String get mareCard4;

  /// No description provided for @mareCard5.
  ///
  /// In it, this message translates to:
  /// **'Una foschia leggera sul pelo dell\'acqua.'**
  String get mareCard5;

  /// No description provided for @mareCard6.
  ///
  /// In it, this message translates to:
  /// **'Scendi di qualche metro.'**
  String get mareCard6;

  /// No description provided for @mareCard7.
  ///
  /// In it, this message translates to:
  /// **'La brezza gira.'**
  String get mareCard7;

  /// No description provided for @mareCard8.
  ///
  /// In it, this message translates to:
  /// **'Respira con la risacca.'**
  String get mareCard8;

  /// No description provided for @mareCard9.
  ///
  /// In it, this message translates to:
  /// **'Una boa cambia luce.'**
  String get mareCard9;

  /// No description provided for @mareCard10.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get mareCard10;

  /// No description provided for @mareMode0.
  ///
  /// In it, this message translates to:
  /// **'Mi lidio, aperto'**
  String get mareMode0;

  /// No description provided for @mareMode1.
  ///
  /// In it, this message translates to:
  /// **'Sol misolidio'**
  String get mareMode1;

  /// No description provided for @mareMode2.
  ///
  /// In it, this message translates to:
  /// **'Si minore, per quarte'**
  String get mareMode2;

  /// No description provided for @mareMode3.
  ///
  /// In it, this message translates to:
  /// **'Re maggiore sospeso'**
  String get mareMode3;

  /// No description provided for @solarisName.
  ///
  /// In it, this message translates to:
  /// **'Il mare che pensa'**
  String get solarisName;

  /// No description provided for @solarisSub.
  ///
  /// In it, this message translates to:
  /// **'Un oceano vivo sotto due soli. Ti ascolta, ti imita e ti restituisce i ricordi, sempre un po\' sbagliati.'**
  String get solarisSub;

  /// No description provided for @solarisAxis.
  ///
  /// In it, this message translates to:
  /// **'Sole'**
  String get solarisAxis;

  /// No description provided for @solarisEndA.
  ///
  /// In it, this message translates to:
  /// **'Sole rosso'**
  String get solarisEndA;

  /// No description provided for @solarisEndB.
  ///
  /// In it, this message translates to:
  /// **'Sole blu'**
  String get solarisEndB;

  /// No description provided for @solarisTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca una luce sotto la superficie per spegnerla o riaccenderla. Quando torni ai comandi dopo tanto silenzio, l\'oceano se ne accorge.'**
  String get solarisTap;

  /// No description provided for @solarisAria.
  ///
  /// In it, this message translates to:
  /// **'Oceano di plasma sotto due soli, uno rosso e uno blu, da cui emergono forme luminose'**
  String get solarisAria;

  /// No description provided for @solarisSlPlasmaName.
  ///
  /// In it, this message translates to:
  /// **'Plasma'**
  String get solarisSlPlasmaName;

  /// No description provided for @solarisSlPlasmaDesc.
  ///
  /// In it, this message translates to:
  /// **'viscosità, glissandi'**
  String get solarisSlPlasmaDesc;

  /// No description provided for @solarisSlMemoryName.
  ///
  /// In it, this message translates to:
  /// **'Ricordi'**
  String get solarisSlMemoryName;

  /// No description provided for @solarisSlMemoryDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto spesso torna un Ospite'**
  String get solarisSlMemoryDesc;

  /// No description provided for @solarisSlMimoName.
  ///
  /// In it, this message translates to:
  /// **'Mimoidi'**
  String get solarisSlMimoName;

  /// No description provided for @solarisSlMimoDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto l\'oceano imita sé stesso'**
  String get solarisSlMimoDesc;

  /// No description provided for @solarisSlFogName.
  ///
  /// In it, this message translates to:
  /// **'Bruma'**
  String get solarisSlFogName;

  /// No description provided for @solarisSlFogDesc.
  ///
  /// In it, this message translates to:
  /// **'vela la superficie'**
  String get solarisSlFogDesc;

  /// No description provided for @solarisSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Vastità'**
  String get solarisSlUmidName;

  /// No description provided for @solarisSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'spazio e riverbero'**
  String get solarisSlUmidDesc;

  /// No description provided for @solarisSlWindName.
  ///
  /// In it, this message translates to:
  /// **'Inquietudine'**
  String get solarisSlWindName;

  /// No description provided for @solarisSlWindDesc.
  ///
  /// In it, this message translates to:
  /// **'desintonia, tremolio'**
  String get solarisSlWindDesc;

  /// No description provided for @solarisSlSlowName.
  ///
  /// In it, this message translates to:
  /// **'Lentezza'**
  String get solarisSlSlowName;

  /// No description provided for @solarisSlSlowDesc.
  ///
  /// In it, this message translates to:
  /// **'respiro delle luci'**
  String get solarisSlSlowDesc;

  /// No description provided for @solarisPreset0.
  ///
  /// In it, this message translates to:
  /// **'Giorno rosso'**
  String get solarisPreset0;

  /// No description provided for @solarisPreset1.
  ///
  /// In it, this message translates to:
  /// **'Giorno blu'**
  String get solarisPreset1;

  /// No description provided for @solarisPreset2.
  ///
  /// In it, this message translates to:
  /// **'Doppio tramonto'**
  String get solarisPreset2;

  /// No description provided for @solarisPreset3.
  ///
  /// In it, this message translates to:
  /// **'L\'oceano dorme'**
  String get solarisPreset3;

  /// No description provided for @solarisCard0.
  ///
  /// In it, this message translates to:
  /// **'L\'oceano trattiene il respiro.'**
  String get solarisCard0;

  /// No description provided for @solarisCard1.
  ///
  /// In it, this message translates to:
  /// **'Il plasma si addensa.'**
  String get solarisCard1;

  /// No description provided for @solarisCard2.
  ///
  /// In it, this message translates to:
  /// **'Un ricordo bussa da sotto la superficie.'**
  String get solarisCard2;

  /// No description provided for @solarisCard3.
  ///
  /// In it, this message translates to:
  /// **'Lascia che il mare imiti sé stesso.'**
  String get solarisCard3;

  /// No description provided for @solarisCard4.
  ///
  /// In it, this message translates to:
  /// **'Una bruma sale dal plasma.'**
  String get solarisCard4;

  /// No description provided for @solarisCard5.
  ///
  /// In it, this message translates to:
  /// **'La stanza si allarga fino all\'orizzonte.'**
  String get solarisCard5;

  /// No description provided for @solarisCard6.
  ///
  /// In it, this message translates to:
  /// **'Smetti di cercare un significato.'**
  String get solarisCard6;

  /// No description provided for @solarisCard7.
  ///
  /// In it, this message translates to:
  /// **'Rallenta: l\'oceano pensa in secoli.'**
  String get solarisCard7;

  /// No description provided for @solarisCard8.
  ///
  /// In it, this message translates to:
  /// **'Una forma dimentica chi imitava.'**
  String get solarisCard8;

  /// No description provided for @solarisCard9.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get solarisCard9;

  /// No description provided for @solarisMode0.
  ///
  /// In it, this message translates to:
  /// **'due soli su Do'**
  String get solarisMode0;

  /// No description provided for @solarisMode1.
  ///
  /// In it, this message translates to:
  /// **'due soli su Re'**
  String get solarisMode1;

  /// No description provided for @solarisMode2.
  ///
  /// In it, this message translates to:
  /// **'due soli su La'**
  String get solarisMode2;

  /// No description provided for @solarisMode3.
  ///
  /// In it, this message translates to:
  /// **'due soli su Mi'**
  String get solarisMode3;

  /// No description provided for @mandalaName.
  ///
  /// In it, this message translates to:
  /// **'Il cerchio paziente'**
  String get mandalaName;

  /// No description provided for @mandalaSub.
  ///
  /// In it, this message translates to:
  /// **'Anelli di ritmo che crescono dal centro come sabbia colorata, sopra un bordone di armonici naturali. A fine sessione il vento li porta via.'**
  String get mandalaSub;

  /// No description provided for @mandalaAxis.
  ///
  /// In it, this message translates to:
  /// **'Materia'**
  String get mandalaAxis;

  /// No description provided for @mandalaEndA.
  ///
  /// In it, this message translates to:
  /// **'Legno'**
  String get mandalaEndA;

  /// No description provided for @mandalaEndB.
  ///
  /// In it, this message translates to:
  /// **'Metallo'**
  String get mandalaEndB;

  /// No description provided for @mandalaTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca un anello per zittirlo o riportarlo. «Soffia» spazza il mandala e lo fa ricominciare dal centro.'**
  String get mandalaTap;

  /// No description provided for @mandalaAria.
  ///
  /// In it, this message translates to:
  /// **'Mandala di sabbia che cresce a cerchi concentrici dal centro'**
  String get mandalaAria;

  /// No description provided for @mandalaSlDensName.
  ///
  /// In it, this message translates to:
  /// **'Densità'**
  String get mandalaSlDensName;

  /// No description provided for @mandalaSlDensDesc.
  ///
  /// In it, this message translates to:
  /// **'colpi su ogni anello'**
  String get mandalaSlDensDesc;

  /// No description provided for @mandalaSlRingsName.
  ///
  /// In it, this message translates to:
  /// **'Anelli'**
  String get mandalaSlRingsName;

  /// No description provided for @mandalaSlRingsDesc.
  ///
  /// In it, this message translates to:
  /// **'fin dove cresce il cerchio'**
  String get mandalaSlRingsDesc;

  /// No description provided for @mandalaSlPureName.
  ///
  /// In it, this message translates to:
  /// **'Purezza'**
  String get mandalaSlPureName;

  /// No description provided for @mandalaSlPureDesc.
  ///
  /// In it, this message translates to:
  /// **'da temperato ad armonici naturali'**
  String get mandalaSlPureDesc;

  /// No description provided for @mandalaSlDroneName.
  ///
  /// In it, this message translates to:
  /// **'Bordone'**
  String get mandalaSlDroneName;

  /// No description provided for @mandalaSlDroneDesc.
  ///
  /// In it, this message translates to:
  /// **'il centro che tiene'**
  String get mandalaSlDroneDesc;

  /// No description provided for @mandalaSlSymName.
  ///
  /// In it, this message translates to:
  /// **'Simmetria'**
  String get mandalaSlSymName;

  /// No description provided for @mandalaSlSymDesc.
  ///
  /// In it, this message translates to:
  /// **'da 4 a 12 assi'**
  String get mandalaSlSymDesc;

  /// No description provided for @mandalaSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Spazio'**
  String get mandalaSlUmidName;

  /// No description provided for @mandalaSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'riverbero'**
  String get mandalaSlUmidDesc;

  /// No description provided for @mandalaSlSlowName.
  ///
  /// In it, this message translates to:
  /// **'Lentezza'**
  String get mandalaSlSlowName;

  /// No description provided for @mandalaSlSlowDesc.
  ///
  /// In it, this message translates to:
  /// **'tempo del respiro'**
  String get mandalaSlSlowDesc;

  /// No description provided for @mandalaPreset0.
  ///
  /// In it, this message translates to:
  /// **'Legno e silenzio'**
  String get mandalaPreset0;

  /// No description provided for @mandalaPreset1.
  ///
  /// In it, this message translates to:
  /// **'Metallo lento'**
  String get mandalaPreset1;

  /// No description provided for @mandalaPreset2.
  ///
  /// In it, this message translates to:
  /// **'Mattino di marimba'**
  String get mandalaPreset2;

  /// No description provided for @mandalaPreset3.
  ///
  /// In it, this message translates to:
  /// **'Solo il centro'**
  String get mandalaPreset3;

  /// No description provided for @mandalaCard0.
  ///
  /// In it, this message translates to:
  /// **'Aggiungi un granello alla volta.'**
  String get mandalaCard0;

  /// No description provided for @mandalaCard1.
  ///
  /// In it, this message translates to:
  /// **'Un anello in più, verso l\'esterno.'**
  String get mandalaCard1;

  /// No description provided for @mandalaCard2.
  ///
  /// In it, this message translates to:
  /// **'Lascia che il centro tenga.'**
  String get mandalaCard2;

  /// No description provided for @mandalaCard3.
  ///
  /// In it, this message translates to:
  /// **'Accorda con l\'orecchio, non con la regola.'**
  String get mandalaCard3;

  /// No description provided for @mandalaCard4.
  ///
  /// In it, this message translates to:
  /// **'Più legno, meno metallo.'**
  String get mandalaCard4;

  /// No description provided for @mandalaCard5.
  ///
  /// In it, this message translates to:
  /// **'Fai brillare il metallo.'**
  String get mandalaCard5;

  /// No description provided for @mandalaCard6.
  ///
  /// In it, this message translates to:
  /// **'Lo spazio tra i colpi è parte del disegno.'**
  String get mandalaCard6;

  /// No description provided for @mandalaCard7.
  ///
  /// In it, this message translates to:
  /// **'Respira più piano.'**
  String get mandalaCard7;

  /// No description provided for @mandalaCard8.
  ///
  /// In it, this message translates to:
  /// **'Un anello cambia passo.'**
  String get mandalaCard8;

  /// No description provided for @mandalaCard9.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get mandalaCard9;

  /// No description provided for @mandalaMode0.
  ///
  /// In it, this message translates to:
  /// **'fondamentale La'**
  String get mandalaMode0;

  /// No description provided for @mandalaMode1.
  ///
  /// In it, this message translates to:
  /// **'fondamentale Sol'**
  String get mandalaMode1;

  /// No description provided for @mandalaMode2.
  ///
  /// In it, this message translates to:
  /// **'fondamentale Si♭'**
  String get mandalaMode2;

  /// No description provided for @mandalaMode3.
  ///
  /// In it, this message translates to:
  /// **'fondamentale Re'**
  String get mandalaMode3;

  /// No description provided for @giardinoName.
  ///
  /// In it, this message translates to:
  /// **'Il tempo del muschio'**
  String get giardinoName;

  /// No description provided for @giardinoSub.
  ///
  /// In it, this message translates to:
  /// **'Un giardino giapponese d\'autunno. Pietre, ghiaia rastrellata, acqua che cade nella giara sepolta, e ogni tanto una corda di koto.'**
  String get giardinoSub;

  /// No description provided for @giardinoAxis.
  ///
  /// In it, this message translates to:
  /// **'Giardino'**
  String get giardinoAxis;

  /// No description provided for @giardinoEndA.
  ///
  /// In it, this message translates to:
  /// **'Secco'**
  String get giardinoEndA;

  /// No description provided for @giardinoEndB.
  ///
  /// In it, this message translates to:
  /// **'Umido'**
  String get giardinoEndB;

  /// No description provided for @giardinoTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca una pietra per zittirla o riportarla. Il muschio cresce piano durante la sessione; a fine sessione scende la sera.'**
  String get giardinoTap;

  /// No description provided for @giardinoAria.
  ///
  /// In it, this message translates to:
  /// **'Giardino giapponese visto dall\'alto con pietre, ghiaia rastrellata, muschio e foglie d\'acero'**
  String get giardinoAria;

  /// No description provided for @giardinoSlMaName.
  ///
  /// In it, this message translates to:
  /// **'Ma'**
  String get giardinoSlMaName;

  /// No description provided for @giardinoSlMaDesc.
  ///
  /// In it, this message translates to:
  /// **'il silenzio tra le cose'**
  String get giardinoSlMaDesc;

  /// No description provided for @giardinoSlWaterName.
  ///
  /// In it, this message translates to:
  /// **'Acqua'**
  String get giardinoSlWaterName;

  /// No description provided for @giardinoSlWaterDesc.
  ///
  /// In it, this message translates to:
  /// **'bambù e giara sepolta'**
  String get giardinoSlWaterDesc;

  /// No description provided for @giardinoSlRainName.
  ///
  /// In it, this message translates to:
  /// **'Pioggia'**
  String get giardinoSlRainName;

  /// No description provided for @giardinoSlRainDesc.
  ///
  /// In it, this message translates to:
  /// **'pioggia fine sulle foglie'**
  String get giardinoSlRainDesc;

  /// No description provided for @giardinoSlKotoName.
  ///
  /// In it, this message translates to:
  /// **'Koto'**
  String get giardinoSlKotoName;

  /// No description provided for @giardinoSlKotoDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto spesso una corda'**
  String get giardinoSlKotoDesc;

  /// No description provided for @giardinoSlWindName.
  ///
  /// In it, this message translates to:
  /// **'Vento'**
  String get giardinoSlWindName;

  /// No description provided for @giardinoSlWindDesc.
  ///
  /// In it, this message translates to:
  /// **'foglie, aceri, desintonia'**
  String get giardinoSlWindDesc;

  /// No description provided for @giardinoSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Spazio'**
  String get giardinoSlUmidName;

  /// No description provided for @giardinoSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'riverbero'**
  String get giardinoSlUmidDesc;

  /// No description provided for @giardinoSlSlowName.
  ///
  /// In it, this message translates to:
  /// **'Lentezza'**
  String get giardinoSlSlowName;

  /// No description provided for @giardinoSlSlowDesc.
  ///
  /// In it, this message translates to:
  /// **'respiro delle pietre'**
  String get giardinoSlSlowDesc;

  /// No description provided for @giardinoPreset0.
  ///
  /// In it, this message translates to:
  /// **'Ghiaia rastrellata'**
  String get giardinoPreset0;

  /// No description provided for @giardinoPreset1.
  ///
  /// In it, this message translates to:
  /// **'Dopo la pioggia'**
  String get giardinoPreset1;

  /// No description provided for @giardinoPreset2.
  ///
  /// In it, this message translates to:
  /// **'Pioggia sul muschio'**
  String get giardinoPreset2;

  /// No description provided for @giardinoPreset3.
  ///
  /// In it, this message translates to:
  /// **'Sera d\'autunno'**
  String get giardinoPreset3;

  /// No description provided for @giardinoCard0.
  ///
  /// In it, this message translates to:
  /// **'Lascia più spazio tra le cose.'**
  String get giardinoCard0;

  /// No description provided for @giardinoCard1.
  ///
  /// In it, this message translates to:
  /// **'Riempi un vuoto, uno solo.'**
  String get giardinoCard1;

  /// No description provided for @giardinoCard2.
  ///
  /// In it, this message translates to:
  /// **'L\'acqua scorre un po\' più forte.'**
  String get giardinoCard2;

  /// No description provided for @giardinoCard3.
  ///
  /// In it, this message translates to:
  /// **'La pioggia smette piano.'**
  String get giardinoCard3;

  /// No description provided for @giardinoCard4.
  ///
  /// In it, this message translates to:
  /// **'Comincia a piovere sul muschio.'**
  String get giardinoCard4;

  /// No description provided for @giardinoCard5.
  ///
  /// In it, this message translates to:
  /// **'Il koto tace.'**
  String get giardinoCard5;

  /// No description provided for @giardinoCard6.
  ///
  /// In it, this message translates to:
  /// **'Qualcuno sfiora una corda.'**
  String get giardinoCard6;

  /// No description provided for @giardinoCard7.
  ///
  /// In it, this message translates to:
  /// **'Il vento muove gli aceri.'**
  String get giardinoCard7;

  /// No description provided for @giardinoCard8.
  ///
  /// In it, this message translates to:
  /// **'La ghiaia si asciuga.'**
  String get giardinoCard8;

  /// No description provided for @giardinoCard9.
  ///
  /// In it, this message translates to:
  /// **'Il muschio beve.'**
  String get giardinoCard9;

  /// No description provided for @giardinoCard10.
  ///
  /// In it, this message translates to:
  /// **'Una pietra cambia voce.'**
  String get giardinoCard10;

  /// No description provided for @giardinoCard11.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get giardinoCard11;

  /// No description provided for @giardinoMode0.
  ///
  /// In it, this message translates to:
  /// **'scala in su Re'**
  String get giardinoMode0;

  /// No description provided for @giardinoMode1.
  ///
  /// In it, this message translates to:
  /// **'scala in su Mi'**
  String get giardinoMode1;

  /// No description provided for @giardinoMode2.
  ///
  /// In it, this message translates to:
  /// **'scala in su La'**
  String get giardinoMode2;

  /// No description provided for @giardinoMode3.
  ///
  /// In it, this message translates to:
  /// **'scala in su Sol'**
  String get giardinoMode3;

  /// No description provided for @escherName.
  ///
  /// In it, this message translates to:
  /// **'Lo strano anello'**
  String get escherName;

  /// No description provided for @escherSub.
  ///
  /// In it, this message translates to:
  /// **'Un motivo che cambia una nota alla volta, un canone che si legge al contrario, una scala che scende per sempre senza mai arrivare. Una tonalità che scivola giù di modo in modo e si ritrova al punto di partenza.'**
  String get escherSub;

  /// No description provided for @escherAxis.
  ///
  /// In it, this message translates to:
  /// **'Scala'**
  String get escherAxis;

  /// No description provided for @escherEndA.
  ///
  /// In it, this message translates to:
  /// **'Scende'**
  String get escherEndA;

  /// No description provided for @escherEndB.
  ///
  /// In it, this message translates to:
  /// **'Sale'**
  String get escherEndB;

  /// No description provided for @escherTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca la figura impossibile per invertire il verso della scala. Al centro la scala resta ferma.'**
  String get escherTap;

  /// No description provided for @escherAria.
  ///
  /// In it, this message translates to:
  /// **'Tassellazione che si trasforma lentamente con al centro un triangolo impossibile percorso da una luce'**
  String get escherAria;

  /// No description provided for @escherSlMetaName.
  ///
  /// In it, this message translates to:
  /// **'Metamorfosi'**
  String get escherSlMetaName;

  /// No description provided for @escherSlMetaDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto spesso cambiano motivo e modo'**
  String get escherSlMetaDesc;

  /// No description provided for @escherSlVertName.
  ///
  /// In it, this message translates to:
  /// **'Vertigine'**
  String get escherSlVertName;

  /// No description provided for @escherSlVertDesc.
  ///
  /// In it, this message translates to:
  /// **'la scala che non finisce'**
  String get escherSlVertDesc;

  /// No description provided for @escherSlCanonName.
  ///
  /// In it, this message translates to:
  /// **'Canone'**
  String get escherSlCanonName;

  /// No description provided for @escherSlCanonDesc.
  ///
  /// In it, this message translates to:
  /// **'la voce che va all\'indietro'**
  String get escherSlCanonDesc;

  /// No description provided for @escherSlAmbName.
  ///
  /// In it, this message translates to:
  /// **'Ambiguità'**
  String get escherSlAmbName;

  /// No description provided for @escherSlAmbDesc.
  ///
  /// In it, this message translates to:
  /// **'figura e sfondo si scambiano'**
  String get escherSlAmbDesc;

  /// No description provided for @escherSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Spazio'**
  String get escherSlUmidName;

  /// No description provided for @escherSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'riverbero'**
  String get escherSlUmidDesc;

  /// No description provided for @escherSlSlowName.
  ///
  /// In it, this message translates to:
  /// **'Lentezza'**
  String get escherSlSlowName;

  /// No description provided for @escherSlSlowDesc.
  ///
  /// In it, this message translates to:
  /// **'passo del motivo e della scala'**
  String get escherSlSlowDesc;

  /// No description provided for @escherPreset0.
  ///
  /// In it, this message translates to:
  /// **'Discesa lenta'**
  String get escherPreset0;

  /// No description provided for @escherPreset1.
  ///
  /// In it, this message translates to:
  /// **'Scala ferma'**
  String get escherPreset1;

  /// No description provided for @escherPreset2.
  ///
  /// In it, this message translates to:
  /// **'Canone del granchio'**
  String get escherPreset2;

  /// No description provided for @escherPreset3.
  ///
  /// In it, this message translates to:
  /// **'Metamorfosi'**
  String get escherPreset3;

  /// No description provided for @escherCard0.
  ///
  /// In it, this message translates to:
  /// **'Cambia una sola nota.'**
  String get escherCard0;

  /// No description provided for @escherCard1.
  ///
  /// In it, this message translates to:
  /// **'Lascia il motivo com\'è, per un po\'.'**
  String get escherCard1;

  /// No description provided for @escherCard2.
  ///
  /// In it, this message translates to:
  /// **'Scendi ancora di un gradino.'**
  String get escherCard2;

  /// No description provided for @escherCard3.
  ///
  /// In it, this message translates to:
  /// **'Sali, per una volta.'**
  String get escherCard3;

  /// No description provided for @escherCard4.
  ///
  /// In it, this message translates to:
  /// **'Lo sfondo diventa figura.'**
  String get escherCard4;

  /// No description provided for @escherCard5.
  ///
  /// In it, this message translates to:
  /// **'Ascolta la voce che va all\'indietro.'**
  String get escherCard5;

  /// No description provided for @escherCard6.
  ///
  /// In it, this message translates to:
  /// **'La vertigine si placa.'**
  String get escherCard6;

  /// No description provided for @escherCard7.
  ///
  /// In it, this message translates to:
  /// **'La stanza diventa più grande.'**
  String get escherCard7;

  /// No description provided for @escherCard8.
  ///
  /// In it, this message translates to:
  /// **'Rallenta il passo.'**
  String get escherCard8;

  /// No description provided for @escherCard9.
  ///
  /// In it, this message translates to:
  /// **'Una nota cambia di posto.'**
  String get escherCard9;

  /// No description provided for @escherCard10.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get escherCard10;

  /// No description provided for @lofiName.
  ///
  /// In it, this message translates to:
  /// **'Lampada spenta'**
  String get lofiName;

  /// No description provided for @lofiSub.
  ///
  /// In it, this message translates to:
  /// **'Un beat lo-fi alla scrivania che, battuta dopo battuta, si scioglie in una marea lenta. Niente si spegne di colpo: la batteria diventa respiro.'**
  String get lofiSub;

  /// No description provided for @lofiAxis.
  ///
  /// In it, this message translates to:
  /// **'Profondità'**
  String get lofiAxis;

  /// No description provided for @lofiEndA.
  ///
  /// In it, this message translates to:
  /// **'Scrivania'**
  String get lofiEndA;

  /// No description provided for @lofiEndB.
  ///
  /// In it, this message translates to:
  /// **'Marea'**
  String get lofiEndB;

  /// No description provided for @lofiTap.
  ///
  /// In it, this message translates to:
  /// **'Tocca la scena per fermare la discesa dove sei, o per farla ripartire.'**
  String get lofiTap;

  /// No description provided for @lofiAria.
  ///
  /// In it, this message translates to:
  /// **'Una stanza di notte con scrivania, lampada, radio e tazza fumante, e una finestra con la pioggia e le luci della città'**
  String get lofiAria;

  /// No description provided for @lofiChips.
  ///
  /// In it, this message translates to:
  /// **'Stazioni della discesa'**
  String get lofiChips;

  /// No description provided for @lofiSlRainName.
  ///
  /// In it, this message translates to:
  /// **'Pioggia'**
  String get lofiSlRainName;

  /// No description provided for @lofiSlRainDesc.
  ///
  /// In it, this message translates to:
  /// **'sul vetro della finestra'**
  String get lofiSlRainDesc;

  /// No description provided for @lofiSlVinylName.
  ///
  /// In it, this message translates to:
  /// **'Vinile'**
  String get lofiSlVinylName;

  /// No description provided for @lofiSlVinylDesc.
  ///
  /// In it, this message translates to:
  /// **'crepitio e polvere'**
  String get lofiSlVinylDesc;

  /// No description provided for @lofiSlSwingName.
  ///
  /// In it, this message translates to:
  /// **'Swing'**
  String get lofiSlSwingName;

  /// No description provided for @lofiSlSwingDesc.
  ///
  /// In it, this message translates to:
  /// **'quanto ciondola il beat'**
  String get lofiSlSwingDesc;

  /// No description provided for @lofiSlFogName.
  ///
  /// In it, this message translates to:
  /// **'Penombra'**
  String get lofiSlFogName;

  /// No description provided for @lofiSlFogDesc.
  ///
  /// In it, this message translates to:
  /// **'il suono si allontana'**
  String get lofiSlFogDesc;

  /// No description provided for @lofiSlUmidName.
  ///
  /// In it, this message translates to:
  /// **'Stanza'**
  String get lofiSlUmidName;

  /// No description provided for @lofiSlUmidDesc.
  ///
  /// In it, this message translates to:
  /// **'riverbero'**
  String get lofiSlUmidDesc;

  /// No description provided for @lofiSlWindName.
  ///
  /// In it, this message translates to:
  /// **'Oscillazione'**
  String get lofiSlWindName;

  /// No description provided for @lofiSlWindDesc.
  ///
  /// In it, this message translates to:
  /// **'il nastro che ondeggia'**
  String get lofiSlWindDesc;

  /// No description provided for @lofiPreset0.
  ///
  /// In it, this message translates to:
  /// **'Scrivania'**
  String get lofiPreset0;

  /// No description provided for @lofiPreset1.
  ///
  /// In it, this message translates to:
  /// **'Lampada'**
  String get lofiPreset1;

  /// No description provided for @lofiPreset2.
  ///
  /// In it, this message translates to:
  /// **'Coperta'**
  String get lofiPreset2;

  /// No description provided for @lofiPreset3.
  ///
  /// In it, this message translates to:
  /// **'Finestra'**
  String get lofiPreset3;

  /// No description provided for @lofiPreset4.
  ///
  /// In it, this message translates to:
  /// **'Marea'**
  String get lofiPreset4;

  /// No description provided for @lofiCard0.
  ///
  /// In it, this message translates to:
  /// **'La pioggia si fa più fitta.'**
  String get lofiCard0;

  /// No description provided for @lofiCard1.
  ///
  /// In it, this message translates to:
  /// **'Smette quasi di piovere.'**
  String get lofiCard1;

  /// No description provided for @lofiCard2.
  ///
  /// In it, this message translates to:
  /// **'Il disco gira ancora un po\'.'**
  String get lofiCard2;

  /// No description provided for @lofiCard3.
  ///
  /// In it, this message translates to:
  /// **'Soffia via la polvere dal vinile.'**
  String get lofiCard3;

  /// No description provided for @lofiCard4.
  ///
  /// In it, this message translates to:
  /// **'Il beat ciondola di più.'**
  String get lofiCard4;

  /// No description provided for @lofiCard5.
  ///
  /// In it, this message translates to:
  /// **'Abbassa la luce di un filo.'**
  String get lofiCard5;

  /// No description provided for @lofiCard6.
  ///
  /// In it, this message translates to:
  /// **'La stanza si allarga.'**
  String get lofiCard6;

  /// No description provided for @lofiCard7.
  ///
  /// In it, this message translates to:
  /// **'Smetti di contare le battute.'**
  String get lofiCard7;

  /// No description provided for @lofiCard8.
  ///
  /// In it, this message translates to:
  /// **'L\'errore è un\'altra stanza della casa.'**
  String get lofiCard8;

  /// No description provided for @lofiMode0.
  ///
  /// In it, this message translates to:
  /// **'Fa maggiore, ii–V–I con le none'**
  String get lofiMode0;

  /// No description provided for @lofiMode1.
  ///
  /// In it, this message translates to:
  /// **'Mi♭ maggiore, Rhodes in cerchio'**
  String get lofiMode1;

  /// No description provided for @lofiMode2.
  ///
  /// In it, this message translates to:
  /// **'Do minore, pioggia in eolio'**
  String get lofiMode2;

  /// No description provided for @lofiMode3.
  ///
  /// In it, this message translates to:
  /// **'La♭ maggiore, discesa per gradi'**
  String get lofiMode3;

  /// No description provided for @lofiMode4.
  ///
  /// In it, this message translates to:
  /// **'Re minore, vamp dorico'**
  String get lofiMode4;

  /// No description provided for @station0.
  ///
  /// In it, this message translates to:
  /// **'Scrivania'**
  String get station0;

  /// No description provided for @station1.
  ///
  /// In it, this message translates to:
  /// **'Lampada'**
  String get station1;

  /// No description provided for @station2.
  ///
  /// In it, this message translates to:
  /// **'Coperta'**
  String get station2;

  /// No description provided for @station3.
  ///
  /// In it, this message translates to:
  /// **'Finestra'**
  String get station3;

  /// No description provided for @station4.
  ///
  /// In it, this message translates to:
  /// **'Marea'**
  String get station4;

  /// No description provided for @sectionIntro.
  ///
  /// In it, this message translates to:
  /// **'introduzione'**
  String get sectionIntro;

  /// No description provided for @sectionA1.
  ///
  /// In it, this message translates to:
  /// **'tema'**
  String get sectionA1;

  /// No description provided for @sectionA2.
  ///
  /// In it, this message translates to:
  /// **'tema'**
  String get sectionA2;

  /// No description provided for @sectionB.
  ///
  /// In it, this message translates to:
  /// **'variazione'**
  String get sectionB;

  /// No description provided for @sectionC.
  ///
  /// In it, this message translates to:
  /// **'ponte'**
  String get sectionC;

  /// No description provided for @sectionDrop.
  ///
  /// In it, this message translates to:
  /// **'senza batteria'**
  String get sectionDrop;

  /// No description provided for @sectionBrk.
  ///
  /// In it, this message translates to:
  /// **'pausa'**
  String get sectionBrk;

  /// No description provided for @note0.
  ///
  /// In it, this message translates to:
  /// **'Do'**
  String get note0;

  /// No description provided for @note1.
  ///
  /// In it, this message translates to:
  /// **'Do♯'**
  String get note1;

  /// No description provided for @note2.
  ///
  /// In it, this message translates to:
  /// **'Re'**
  String get note2;

  /// No description provided for @note3.
  ///
  /// In it, this message translates to:
  /// **'Mi♭'**
  String get note3;

  /// No description provided for @note4.
  ///
  /// In it, this message translates to:
  /// **'Mi'**
  String get note4;

  /// No description provided for @note5.
  ///
  /// In it, this message translates to:
  /// **'Fa'**
  String get note5;

  /// No description provided for @note6.
  ///
  /// In it, this message translates to:
  /// **'Fa♯'**
  String get note6;

  /// No description provided for @note7.
  ///
  /// In it, this message translates to:
  /// **'Sol'**
  String get note7;

  /// No description provided for @note8.
  ///
  /// In it, this message translates to:
  /// **'La♭'**
  String get note8;

  /// No description provided for @note9.
  ///
  /// In it, this message translates to:
  /// **'La'**
  String get note9;

  /// No description provided for @note10.
  ///
  /// In it, this message translates to:
  /// **'Si♭'**
  String get note10;

  /// No description provided for @note11.
  ///
  /// In it, this message translates to:
  /// **'Si'**
  String get note11;

  /// No description provided for @escherMode0.
  ///
  /// In it, this message translates to:
  /// **'lidio'**
  String get escherMode0;

  /// No description provided for @escherMode1.
  ///
  /// In it, this message translates to:
  /// **'ionico'**
  String get escherMode1;

  /// No description provided for @escherMode2.
  ///
  /// In it, this message translates to:
  /// **'misolidio'**
  String get escherMode2;

  /// No description provided for @escherMode3.
  ///
  /// In it, this message translates to:
  /// **'dorico'**
  String get escherMode3;

  /// No description provided for @escherMode4.
  ///
  /// In it, this message translates to:
  /// **'eolio'**
  String get escherMode4;

  /// No description provided for @escherMode5.
  ///
  /// In it, this message translates to:
  /// **'frigio'**
  String get escherMode5;

  /// No description provided for @escherMode6.
  ///
  /// In it, this message translates to:
  /// **'locrio'**
  String get escherMode6;

  /// No description provided for @appTitle.
  ///
  /// In it, this message translates to:
  /// **'Altrove'**
  String get appTitle;

  /// No description provided for @enterDream.
  ///
  /// In it, this message translates to:
  /// **'Entra nel sogno'**
  String get enterDream;

  /// No description provided for @play.
  ///
  /// In it, this message translates to:
  /// **'Avvia'**
  String get play;

  /// No description provided for @pause.
  ///
  /// In it, this message translates to:
  /// **'Pausa'**
  String get pause;

  /// No description provided for @volume.
  ///
  /// In it, this message translates to:
  /// **'Volume'**
  String get volume;

  /// No description provided for @seedTitle.
  ///
  /// In it, this message translates to:
  /// **'Seme del sogno'**
  String get seedTitle;

  /// No description provided for @seedLabel.
  ///
  /// In it, this message translates to:
  /// **'Parola seme'**
  String get seedLabel;

  /// No description provided for @seedButton.
  ///
  /// In it, this message translates to:
  /// **'Sogna'**
  String get seedButton;

  /// No description provided for @seedNote.
  ///
  /// In it, this message translates to:
  /// **'Ogni parola genera sempre lo stesso sogno: scala, note e periodi dei loop.'**
  String get seedNote;

  /// No description provided for @modeNow.
  ///
  /// In it, this message translates to:
  /// **'Ora: {mode}.'**
  String modeNow(String mode);

  /// No description provided for @descentTitle.
  ///
  /// In it, this message translates to:
  /// **'Discesa'**
  String get descentTitle;

  /// No description provided for @descentStop.
  ///
  /// In it, this message translates to:
  /// **'Ferma'**
  String get descentStop;

  /// No description provided for @minutes.
  ///
  /// In it, this message translates to:
  /// **'{n} min'**
  String minutes(int n);

  /// No description provided for @descentNote.
  ///
  /// In it, this message translates to:
  /// **'La Profondità scende da sola fino alla Marea, poi la Marea resta per sempre. Puoi spostare il cursore quando vuoi: la discesa riparte da lì. Tocca la scena per fermarla dove sei.'**
  String get descentNote;

  /// No description provided for @atmosphereTitle.
  ///
  /// In it, this message translates to:
  /// **'Atmosfera'**
  String get atmosphereTitle;

  /// No description provided for @tapeTitle.
  ///
  /// In it, this message translates to:
  /// **'Nastro'**
  String get tapeTitle;

  /// No description provided for @tapeWear.
  ///
  /// In it, this message translates to:
  /// **'Usura'**
  String get tapeWear;

  /// No description provided for @tapeNew.
  ///
  /// In it, this message translates to:
  /// **'nastro nuovo'**
  String get tapeNew;

  /// No description provided for @tapeSomePasses.
  ///
  /// In it, this message translates to:
  /// **'qualche passaggio'**
  String get tapeSomePasses;

  /// No description provided for @tapeWorn.
  ///
  /// In it, this message translates to:
  /// **'consumato'**
  String get tapeWorn;

  /// No description provided for @tapeMemory.
  ///
  /// In it, this message translates to:
  /// **'quasi un ricordo'**
  String get tapeMemory;

  /// No description provided for @tapeAging.
  ///
  /// In it, this message translates to:
  /// **'Il nastro invecchia durante la sessione'**
  String get tapeAging;

  /// No description provided for @sessionTitle.
  ///
  /// In it, this message translates to:
  /// **'Sessione'**
  String get sessionTitle;

  /// No description provided for @sessionEndless.
  ///
  /// In it, this message translates to:
  /// **'Infinita'**
  String get sessionEndless;

  /// No description provided for @sessionNote.
  ///
  /// In it, this message translates to:
  /// **'Il suono entra piano, resta stabile e si scioglie negli ultimi minuti.'**
  String get sessionNote;

  /// No description provided for @driftTitle.
  ///
  /// In it, this message translates to:
  /// **'Deriva'**
  String get driftTitle;

  /// No description provided for @driftLabel.
  ///
  /// In it, this message translates to:
  /// **'Carte oblique: ogni pochi minuti il sogno si sposta da solo'**
  String get driftLabel;

  /// No description provided for @placesTitle.
  ///
  /// In it, this message translates to:
  /// **'Luoghi del sogno'**
  String get placesTitle;

  /// No description provided for @zenButton.
  ///
  /// In it, this message translates to:
  /// **'Non toccarmi'**
  String get zenButton;

  /// No description provided for @zenNote.
  ///
  /// In it, this message translates to:
  /// **'Nasconde i comandi e lascia solo il respiro. Tocca la scena per tornare.'**
  String get zenNote;

  /// No description provided for @solarisCycle.
  ///
  /// In it, this message translates to:
  /// **'I due soli si alternano da soli'**
  String get solarisCycle;

  /// No description provided for @mandalaBlow.
  ///
  /// In it, this message translates to:
  /// **'Soffia via il mandala'**
  String get mandalaBlow;

  /// No description provided for @settingsTitle.
  ///
  /// In it, this message translates to:
  /// **'Impostazioni'**
  String get settingsTitle;

  /// No description provided for @settingsParallax.
  ///
  /// In it, this message translates to:
  /// **'Parallasse: la scena segue il movimento del telefono'**
  String get settingsParallax;

  /// No description provided for @settingsKeepScreenOn.
  ///
  /// In it, this message translates to:
  /// **'Tieni lo schermo acceso'**
  String get settingsKeepScreenOn;

  /// No description provided for @waiting.
  ///
  /// In it, this message translates to:
  /// **'In attesa'**
  String get waiting;

  /// No description provided for @paused.
  ///
  /// In it, this message translates to:
  /// **'In pausa'**
  String get paused;

  /// No description provided for @timeLeft.
  ///
  /// In it, this message translates to:
  /// **'Resta {time}'**
  String timeLeft(String time);

  /// No description provided for @flyingFor.
  ///
  /// In it, this message translates to:
  /// **'In volo da {time}'**
  String flyingFor(String time);

  /// No description provided for @atSeaFor.
  ///
  /// In it, this message translates to:
  /// **'In mare da {time}'**
  String atSeaFor(String time);

  /// No description provided for @inTide.
  ///
  /// In it, this message translates to:
  /// **'In marea'**
  String get inTide;

  /// No description provided for @descentPaused.
  ///
  /// In it, this message translates to:
  /// **'Discesa in pausa'**
  String get descentPaused;

  /// No description provided for @tideIn.
  ///
  /// In it, this message translates to:
  /// **'Marea tra {time}'**
  String tideIn(String time);

  /// No description provided for @descentStopped.
  ///
  /// In it, this message translates to:
  /// **'Discesa ferma'**
  String get descentStopped;

  /// No description provided for @statusMode.
  ///
  /// In it, this message translates to:
  /// **'{env} · {mode}'**
  String statusMode(String env, String mode);

  /// No description provided for @sessionEndTerminal.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa. Il terminal si svuota.'**
  String get sessionEndTerminal;

  /// No description provided for @sessionEndMare.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa. La marea si ritira.'**
  String get sessionEndMare;

  /// No description provided for @sessionEndSolaris.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa. L\'oceano torna a dormire.'**
  String get sessionEndSolaris;

  /// No description provided for @sessionEndMandala.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa. La sabbia torna al vento.'**
  String get sessionEndMandala;

  /// No description provided for @sessionEndGiardino.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa. Nel giardino è sera.'**
  String get sessionEndGiardino;

  /// No description provided for @sessionEndLofi.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa.'**
  String get sessionEndLofi;

  /// No description provided for @sessionEndEscher.
  ///
  /// In it, this message translates to:
  /// **'Sessione conclusa. La scala si ferma.'**
  String get sessionEndEscher;

  /// No description provided for @newDream.
  ///
  /// In it, this message translates to:
  /// **'Nuovo sogno: {mode}'**
  String newDream(String mode);

  /// No description provided for @cardRises.
  ///
  /// In it, this message translates to:
  /// **'{param} sale piano'**
  String cardRises(String param);

  /// No description provided for @cardFalls.
  ///
  /// In it, this message translates to:
  /// **'{param} scende piano'**
  String cardFalls(String param);

  /// No description provided for @cardNoteChanges.
  ///
  /// In it, this message translates to:
  /// **'Una nota cambia'**
  String get cardNoteChanges;

  /// No description provided for @cardRhythmTurns.
  ///
  /// In it, this message translates to:
  /// **'Un ritmo ruota'**
  String get cardRhythmTurns;

  /// No description provided for @cardMelodyChanges.
  ///
  /// In it, this message translates to:
  /// **'La melodia cambia una nota'**
  String get cardMelodyChanges;

  /// No description provided for @muteTerminalOff.
  ///
  /// In it, this message translates to:
  /// **'Orbita {n} in silenzio'**
  String muteTerminalOff(int n);

  /// No description provided for @muteTerminalOn.
  ///
  /// In it, this message translates to:
  /// **'Orbita {n} di nuovo in volo'**
  String muteTerminalOn(int n);

  /// No description provided for @muteMareOff.
  ///
  /// In it, this message translates to:
  /// **'Boa {n} spenta'**
  String muteMareOff(int n);

  /// No description provided for @muteMareOn.
  ///
  /// In it, this message translates to:
  /// **'Boa {n} di nuovo accesa'**
  String muteMareOn(int n);

  /// No description provided for @muteSolarisOff.
  ///
  /// In it, this message translates to:
  /// **'Luce {n} spenta'**
  String muteSolarisOff(int n);

  /// No description provided for @muteSolarisOn.
  ///
  /// In it, this message translates to:
  /// **'Luce {n} di nuovo accesa'**
  String muteSolarisOn(int n);

  /// No description provided for @muteGiardinoOff.
  ///
  /// In it, this message translates to:
  /// **'Pietra {n} in silenzio'**
  String muteGiardinoOff(int n);

  /// No description provided for @muteGiardinoOn.
  ///
  /// In it, this message translates to:
  /// **'Pietra {n} di nuovo viva'**
  String muteGiardinoOn(int n);

  /// No description provided for @ringOff.
  ///
  /// In it, this message translates to:
  /// **'Anello {n} in silenzio'**
  String ringOff(int n);

  /// No description provided for @ringOn.
  ///
  /// In it, this message translates to:
  /// **'Anello {n} di nuovo in cammino'**
  String ringOn(int n);

  /// No description provided for @sandBlows.
  ///
  /// In it, this message translates to:
  /// **'La sabbia vola via'**
  String get sandBlows;

  /// No description provided for @escherFlip.
  ///
  /// In it, this message translates to:
  /// **'La scala cambia verso'**
  String get escherFlip;

  /// No description provided for @oceanNotices.
  ///
  /// In it, this message translates to:
  /// **'L\'oceano si accorge di te'**
  String get oceanNotices;

  /// No description provided for @descentToTide.
  ///
  /// In it, this message translates to:
  /// **'Discesa verso la Marea: {n} minuti per tutto il percorso'**
  String descentToTide(int n);

  /// No description provided for @descentHeldAt.
  ///
  /// In it, this message translates to:
  /// **'Discesa ferma: resti a {station}'**
  String descentHeldAt(String station);

  /// No description provided for @descentPausedAt.
  ///
  /// In it, this message translates to:
  /// **'Discesa in pausa: resti a {station}'**
  String descentPausedAt(String station);

  /// No description provided for @descentResumes.
  ///
  /// In it, this message translates to:
  /// **'La discesa riprende'**
  String get descentResumes;

  /// No description provided for @guestReturns.
  ///
  /// In it, this message translates to:
  /// **'Torna un ricordo: «{word}»'**
  String guestReturns(String word);

  /// No description provided for @guestIntact.
  ///
  /// In it, this message translates to:
  /// **'quasi intatto'**
  String get guestIntact;

  /// No description provided for @guestDifferent.
  ///
  /// In it, this message translates to:
  /// **'un po\' diverso'**
  String get guestDifferent;

  /// No description provided for @guestUnrecognisable.
  ///
  /// In it, this message translates to:
  /// **'irriconoscibile, eppure familiare'**
  String get guestUnrecognisable;

  /// No description provided for @showControls.
  ///
  /// In it, this message translates to:
  /// **'Mostra i comandi'**
  String get showControls;

  /// No description provided for @moreControls.
  ///
  /// In it, this message translates to:
  /// **'Altri comandi'**
  String get moreControls;

  /// No description provided for @environmentTitle.
  ///
  /// In it, this message translates to:
  /// **'Ambiente'**
  String get environmentTitle;

  /// No description provided for @solarisRedDay.
  ///
  /// In it, this message translates to:
  /// **'giorno rosso'**
  String get solarisRedDay;

  /// No description provided for @solarisBlueDay.
  ///
  /// In it, this message translates to:
  /// **'giorno blu'**
  String get solarisBlueDay;

  /// No description provided for @solarisDusk.
  ///
  /// In it, this message translates to:
  /// **'doppio tramonto'**
  String get solarisDusk;

  /// No description provided for @solarisWatches.
  ///
  /// In it, this message translates to:
  /// **'ti osserva'**
  String get solarisWatches;

  /// No description provided for @solarisListens.
  ///
  /// In it, this message translates to:
  /// **'ti ascolta'**
  String get solarisListens;

  /// No description provided for @solarisDreams.
  ///
  /// In it, this message translates to:
  /// **'sogna'**
  String get solarisDreams;

  /// No description provided for @mandalaRings.
  ///
  /// In it, this message translates to:
  /// **'{revealed} anelli su {allowed}'**
  String mandalaRings(int revealed, int allowed);

  /// No description provided for @mandalaAxes.
  ///
  /// In it, this message translates to:
  /// **'{n} assi'**
  String mandalaAxes(int n);

  /// No description provided for @escherStairDown.
  ///
  /// In it, this message translates to:
  /// **'la scala scende'**
  String get escherStairDown;

  /// No description provided for @escherStairUp.
  ///
  /// In it, this message translates to:
  /// **'la scala sale'**
  String get escherStairUp;

  /// No description provided for @escherStairStill.
  ///
  /// In it, this message translates to:
  /// **'la scala è ferma'**
  String get escherStairStill;

  /// No description provided for @bpm.
  ///
  /// In it, this message translates to:
  /// **'{n} BPM'**
  String bpm(int n);

  /// No description provided for @nextEnvironment.
  ///
  /// In it, this message translates to:
  /// **'Ambiente successivo'**
  String get nextEnvironment;

  /// No description provided for @previousEnvironment.
  ///
  /// In it, this message translates to:
  /// **'Ambiente precedente'**
  String get previousEnvironment;
}

class _AppLocalizationsDelegate
    extends LocalizationsDelegate<AppLocalizations> {
  const _AppLocalizationsDelegate();

  @override
  Future<AppLocalizations> load(Locale locale) {
    return SynchronousFuture<AppLocalizations>(lookupAppLocalizations(locale));
  }

  @override
  bool isSupported(Locale locale) =>
      <String>['en', 'it'].contains(locale.languageCode);

  @override
  bool shouldReload(_AppLocalizationsDelegate old) => false;
}

AppLocalizations lookupAppLocalizations(Locale locale) {
  // Lookup logic when only language code is specified.
  switch (locale.languageCode) {
    case 'en':
      return AppLocalizationsEn();
    case 'it':
      return AppLocalizationsIt();
  }

  throw FlutterError(
    'AppLocalizations.delegate failed to load unsupported locale "$locale". This is likely '
    'an issue with the localizations generation tool. Please file an issue '
    'on GitHub with a reproducible sample app and the gen-l10n configuration '
    'that was used.',
  );
}
