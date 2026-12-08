#include <string>
#include <vector>
#include <functional>
#include <cmath>
#include <thread>
#include <chrono>
#include <ftxui/ftxui.hpp>
#include <locale>

//for message board
enum Message {
	intro,
	ratBuy, ratUpgrade,
	mongerBuy, mongerUpgrade,
	farmBuy, farmUpgrade,
	plantBuy, plantUpgrade,
	caveBuy, caveUpgrade,
	fountainBuy, fountainUpgrade,
	rocketBuy,
	accumBuy, accumUpgrade
};

class MessageBoard {

public:
	Message current = intro;

	std::vector<std::string> messageBank = {
		"Some say the moon is made of cheese",
		"You’ve started enlisting rats to steal cheese on your behalf",
		"With specialist training, your rats can now steal more effectively",
		"You’ve begun staffing full-time cheese brokers",
		"Thanks to AI-augmented workflows, your cheese mongers can now buy and sell more efficiently",
		"You’ve gone straight to the source: controlling the milk supply",
		"By investing in sophisticated multi-milker technology, you can extract much more dairy product from your livestock",
		"Organic production can’t keep up, you’ve decided to start producing synthetic “cheese products” at scale",
		"Your cheese synthesizers are now powered by nuclear fusion",
		"In your relentless pursuit, you’ve discovered massive cheese deposits deep within the earth",
		"You’ve paid off local politicians to approve your cheese fracking permits",
		"Ponce de Leon dreamt of finding the legendary Fountains of Cheese, now you’ve claimed them for yourself",
		"Your countless sacrifices to the cheese divinity are paying off",
		"You’ve left your empire behind, to find out for yourself. Is the moon truly made of cheese?\n\n",
		"Your cheese hoard shows multiplicative properties when left unobserved",
		"Time begins to warp around your amassed cheese hoard... strange",
	};

	ftxui::Element displayMessage() const {
		return ftxui::text(messageBank[current]);
	}

	void updateMessage(Message update) {
		current = update;
	}
};

//define shared button visual behaviors. This was a tough one
class ShopButton {
	bool hovered = 0;
	std::function<bool()> canAfford; //callback, each gen will have different conditions, allows it to be defined dynamically
	ftxui::Component component;

public:
	ShopButton(std::string label,		//text to show
		std::function<bool()> af,		//can it be afforded condition
		std::function<void()> click)	//what to do when clicked
		: canAfford(af)
	{
		ftxui::ButtonOption option;
		option.transform = [this](const ftxui::EntryState& state) {	//what to draw each frame, based on this button's states
			ftxui::Element e = ftxui::text(" " + state.label + " ");
			if (!canAfford()) {
				return e | ftxui::dim;
			}
			if (hovered) {
				return e | ftxui::inverted;
			}
			return e;
			};

		auto button = ftxui::Button(label, click, option);	//create a button, w/ above args

		component = ftxui::Hoverable(button, &hovered);		//wrap button so FTXUI can update hovered state as mouse moves
	}

	ftxui::Component getComponent() const { return component; }
	ftxui::Element Render() const { return component->Render(); }
};

class Generator {
	std::string name;
	int count = 0, upgradeThreshBase = 5, //TUNE
		upgradeThreshCurrent, upgradeCount = 0;
	double initialCost, scaledCost, upgradeCost, prodRate, costScalar, upgradeScalar = 1.0;
	double& curds;
	ftxui::Color windowColor;
	Message buy, upgrade;
	MessageBoard& board;
	ShopButton buyButton;
	ShopButton upgradeButton;

public:
	Generator(std::string n, double ic, double s, double p, double uc, ftxui::Color cl, double& cRef, Message bm, Message um, MessageBoard& mb)
		: name(n), initialCost(ic), scaledCost(initialCost), costScalar(s), prodRate(p), upgradeCost(uc),
		upgradeThreshCurrent(upgradeThreshBase), windowColor(cl), curds(cRef), buy(bm), upgrade(um), board(mb),
		buyButton("[ BUY ]", 
			[this] { return curds >= scaledCost; },
			[this] { tryPurchase(curds); }),
		upgradeButton("[ UPGRADE ]", 
			[this] { return (curds >= upgradeCost) && (count >= upgradeThreshCurrent);  },
			[this] { tryUpgrade(curds); })
		{
	}

	//group object's buttons for component tree
	ftxui::Component getComponent() {
		return ftxui::Container::Vertical({ buyButton.getComponent(), upgradeButton.getComponent()}); 
	}

	double getCPS() const {
		double CPS = (count * prodRate) * upgradeScalar; //from MoIG
		return CPS;
	}

	ftxui::Element displayInfo() const {
		return ftxui::window(
			ftxui::text(name) | ftxui::bold,
			ftxui::vbox({
				ftxui::text("Owned: " + std::to_string(count)),
				ftxui::text("CPS Each: " + std::format(std::locale("en-US"), "{:.1Lf}", (prodRate * upgradeScalar))),
				ftxui::text("COST: " + std::format(std::locale("en-US"), "{:.0Lf}", scaledCost)),
				buyButton.Render(),
				count >= 4 ? ftxui::vbox({
					ftxui::text("Current Mult: x" + std::format("{:.0f}", upgradeScalar)),
					ftxui::text("UPG Req: " + std::to_string(upgradeThreshCurrent) + " owned"),
					ftxui::text("UPG COST: " + std::format(std::locale("en-US"), "{:.0Lf}", upgradeCost)),
					upgradeButton.Render()
					})
				: ftxui::emptyElement(),
				/*buyButton.Render(),
				count >= 4 ? upgradeButton.Render() : ftxui::emptyElement(),*/
				})) | ftxui::color(windowColor);
	}

	ftxui::Element displayCPS() const {
		if (count > 0) {
			return ftxui::text(name + ": " + std::format(std::locale("en-US"), "{:.1Lf}", getCPS()) + "  ") | ftxui::color(windowColor);
		}
		return ftxui::emptyElement();
	}
	
	//show conditions
	bool isVisible(double& producedCurds) {
		return producedCurds >= initialCost / 2;
	}

	void tryPurchase(double& currentCurds) { 
		if (currentCurds >= scaledCost) {
			currentCurds -= scaledCost;
			count++;
			scaledCost = initialCost * std::pow(costScalar, count); //from MoIG
			if (count == 1) {
				board.updateMessage(buy);
			}
		}
	}
	void tryUpgrade(double& currentCurds) {
		if (currentCurds >= upgradeCost && count >= upgradeThreshCurrent) {
			currentCurds -= upgradeCost;
			upgradeCount++;
			upgradeScalar *= 2; //TUNE
			upgradeCost *= 4; //TUNE
			upgradeThreshCurrent += upgradeThreshBase;
			if (upgradeCount == 1) {
				board.updateMessage(upgrade);
			}
		}
	}
};

class Accumulator {
	std::chrono::steady_clock::time_point timeStamp;
	std::chrono::steady_clock::time_point& now;
	std::chrono::seconds thresh{ 120 }; //duration taken before granting curds
	std::chrono::seconds upgradeReduction{ 15 };
	bool hasPurchased = 0;
	int durationToGrant = 60; //seconds worth of generation given when thresh is reached
	int upgradeCount = 0, upgradeLimit = 7;
	double  cost = 20000, upgradeCost = 25000;
	double& curds;
	ShopButton buyButton;
	ShopButton upgradeButton;
	MessageBoard& board;

public:
	float accumProgress = 0.0;
	Accumulator(double& cRef, std::chrono::steady_clock::time_point& n, MessageBoard& mb)
		: curds(cRef), now(n), board(mb),
		buyButton("[ BUY ]",
			[this] { return hasPurchased == 0 && curds >= cost;  },
			[this] { tryPurchase(curds, now);  }),
		upgradeButton("[ UPGRADE ]",
			[this] { return upgradeCount < upgradeLimit && curds >= upgradeCost && hasPurchased == 1; },
			[this] { tryUpgrade(curds); })
	{}
	
	ftxui::Component getComponent() {
		return ftxui::Container::Vertical({ buyButton.getComponent(), upgradeButton.getComponent()}); //group object's buttons for component tree
	}

	bool isVisible(double& producedCurds) {
		return producedCurds >= cost / 2;
	}

	void tryPurchase(double& currentCurds, std::chrono::steady_clock::time_point& now) {
		if (hasPurchased == 0 && currentCurds >= cost) {
			hasPurchased = 1;
			currentCurds -= cost;
			timeStamp = now;
			board.updateMessage(accumBuy);
		}
	}

	void tryUpgrade(double& currentCurds) {
		if (upgradeCount < upgradeLimit && currentCurds >= upgradeCost && hasPurchased == 1) {
			currentCurds -= upgradeCost;
			thresh -= upgradeReduction; 
			upgradeCost *= 5;
			upgradeCount++;
			if (upgradeCount == 1) {
				board.updateMessage(accumUpgrade);
			}
		}
		//else (you've hit the limit) message board? kinda covered by button dim now
	}

	void Call(std::chrono::steady_clock::time_point now, double& currentCurds, double& curdsPerSecond, double& producedCurds) {
		if (hasPurchased == 1) {
			accumProgress = static_cast<float>(std::chrono::duration<double>(now - timeStamp) / thresh); //lots of type conversions goin on. gauge expects float
			if (now - timeStamp >= thresh) {
				currentCurds += curdsPerSecond * durationToGrant;
				producedCurds += curdsPerSecond * durationToGrant;
				timeStamp = now;
			}
		}
	}

	ftxui::Element progressBar() const {
		return ftxui::hbox({
		ftxui::text("Progress (Time Elapsed): "),
		ftxui::gauge(accumProgress) | ftxui::flex,
		ftxui::text(" " + std::to_string(int(accumProgress * 100)) + "%"),
			});
	}

	ftxui::Element displayInfo() const {
		return ftxui::window(
			ftxui::text("CURD ACCUMULATOR") | ftxui::bold,
			ftxui::vbox({
				ftxui::hbox({
					ftxui::text("Grants one minute of CPS every " + std::format("{}", thresh)),
					hasPurchased == 1 && upgradeCount < 7 ? ftxui::text("  Upgrade to reduce wait by " + std::format("{}", upgradeReduction)) : ftxui::emptyElement(),
				}),
				ftxui::hbox({
					hasPurchased == 0 ? ftxui::text("Cost: " + std::format(std::locale("en-US"), "{:.0Lf}", cost) + "  ") : ftxui::emptyElement(),
					hasPurchased == 1 && upgradeCount < 7 ? ftxui::text("UPG Cost: " + std::format(std::locale("en-US"), "{:.0Lf}", upgradeCost)) : ftxui::emptyElement(),
					hasPurchased == 0 ? buyButton.Render() : ftxui::emptyElement(),
					hasPurchased == 1 && upgradeCount < 7 ? upgradeButton.Render() : ftxui::emptyElement(),
				}),
				progressBar(),
				})
				) | ftxui::color(ftxui::Color::Yellow);
	}
};

int main()
{
	double currentCurds = 0, producedCurds = 0, curdsPerSecond = 0;
	bool running = 1;

	MessageBoard msgBoard;

	//				name				cost		cScalar	CPS		uCost
	Generator gen1("RATS",				20,			1.15,	0.3,	200,			ftxui::Color::White, currentCurds, ratBuy, ratUpgrade, msgBoard);
	Generator gen2("MONGERS",			300,		1.15,	2,		3000,			ftxui::Color::DarkOrange, currentCurds, mongerBuy, mongerUpgrade, msgBoard);
	Generator gen3("DAIRY FARMS",		4800,		1.15,	40,		48000,			ftxui::Color::Yellow, currentCurds, farmBuy, farmUpgrade, msgBoard);
	Generator gen4("INDUSTRIAL PLANTS",	170000,		1.15,	800,	1700000,		ftxui::Color::PaleTurquoise1, currentCurds, plantBuy, plantUpgrade, msgBoard);
	Generator gen5("CHEESE CAVES",		4500000,	1.15,	18000,	40000000,		ftxui::Color::BlueLight, currentCurds, caveBuy, caveUpgrade, msgBoard);
	Generator gen6("FONDUE FOUNTAINS",	600000000,	1.15,	4000000,12000000000,	ftxui::Color::GreenLight, currentCurds, fountainBuy, fountainUpgrade, msgBoard);
	
	//time stuff init
	auto now = std::chrono::steady_clock::now();
	auto lastTime = std::chrono::steady_clock::now();
	double elapsedSeconds;
	
	Accumulator curdAccum(currentCurds, now, msgBoard);

	//MANUAL CLICK button functions. Maybe move to class later..
	int curdsPerClick = 1, clickUpgradeCount = 0;
	double clickCostScalar = 1.07, clickUpgradeCost = 20;

	auto curdButton = ftxui::Button("CLICK for cheese curds", [&] { currentCurds += curdsPerClick; producedCurds += curdsPerClick; }, ftxui::ButtonOption::Animated());
	auto clickUpgIsVisible = [&] { return producedCurds >= 150;  };

	ShopButton clickUpgradeButton("[ UPGRADE ]",
		[&] { return currentCurds >= clickUpgradeCost;  },
		[&] { if (currentCurds >= clickUpgradeCost) {
			currentCurds -= clickUpgradeCost;
			clickUpgradeCount++;
			curdsPerClick *= 2;
			clickUpgradeCost = clickUpgradeCost * (clickCostScalar * (clickUpgradeCount + 1));
			}
		});

	//ROCKET functions
	double rocketCost = 150000000000; //TUNE
	bool rocketOwned = 0;
	
	auto rocketIsVisible = [&] { return producedCurds >= 70000000000;  };

	ShopButton buyRocket("[ BUY ]",
		[&] { return currentCurds >= rocketCost; },
		[&] { if (currentCurds >= rocketCost) {
			currentCurds -= rocketCost;
			msgBoard.updateMessage(rocketBuy);
			rocketOwned = 1;
			}
		});
	
	//FTXUI component tree, all the interactive stuff
	auto allButtons = ftxui::Container::Horizontal({
		curdButton,
		clickUpgradeButton.getComponent(),
		gen1.getComponent(),
		gen2.getComponent(),
		gen3.getComponent(),
		gen4.getComponent(),
		gen5.getComponent(),
		gen6.getComponent(),
		curdAccum.getComponent(),
		buyRocket.getComponent(),
		});

	//FTXUI setup, define interactive layer on terminal window
	ftxui::ScreenInteractive screen = ftxui::ScreenInteractive::Fullscreen();

	//FTXUI "master" component, sends Events (clicks) down the tree
	//Drawing is done by 1 big lambda
	ftxui::Component renderer = ftxui::Renderer(allButtons, [&] {
		
		// end game display
		if (rocketOwned == 1) {
			return ftxui::vbox({
				msgBoard.displayMessage(),
				ftxui::text("thank you for playing!"),
				}) | ftxui::border;
		}

		//normal game display
		return ftxui::vbox({
			msgBoard.displayMessage(),
				ftxui::separator(),
			ftxui::hbox({	//global stuff + manual click button
				ftxui::vbox({
					ftxui::text("CURRENT CURDS: " + std::format(std::locale("en-US"), "{:.0Lf}", currentCurds)) | ftxui::color(ftxui::Color::Yellow) | ftxui::bold,
					curdsPerSecond > 0 ? ftxui::text("TOTAL Curds Per Second: " + std::format(std::locale("en-US"), "{:.1Lf}", curdsPerSecond)) : ftxui::emptyElement(),
					ftxui::hbox({ gen1.displayCPS(), gen2.displayCPS(), gen3.displayCPS(), }),
					ftxui::hbox({ gen4.displayCPS(), gen5.displayCPS(), gen6.displayCPS(), }),
				}),
				ftxui::filler(),
				clickUpgIsVisible() ? ftxui::window(
					ftxui::text("PER CLICK") | ftxui::bold,
					ftxui::vbox({
						ftxui::text("Curds Produced: " + std::to_string(curdsPerClick)),
						ftxui::text("Upgrade COST: " + std::format(std::locale("en-US"), "{:.0Lf}", clickUpgradeCost)),
						clickUpgradeButton.Render(),
					})
				) : ftxui::emptyElement(),
				curdButton->Render(),
			}),
			ftxui::separator(),
			ftxui::hbox({	//generators
				gen1.isVisible(producedCurds) ? gen1.displayInfo() : ftxui::emptyElement(),
				gen2.isVisible(producedCurds) ? gen2.displayInfo() : ftxui::emptyElement(),
				gen3.isVisible(producedCurds) ? gen3.displayInfo() : ftxui::emptyElement(),
				gen4.isVisible(producedCurds) ? gen4.displayInfo() : ftxui::emptyElement(),
				gen5.isVisible(producedCurds) ? gen5.displayInfo() : ftxui::emptyElement(),
				gen6.isVisible(producedCurds) ? gen6.displayInfo() : ftxui::emptyElement(),
			}),
			ftxui::separator(),
			curdAccum.isVisible(producedCurds) ? curdAccum.displayInfo() : ftxui::emptyElement(), //accumulator
			rocketIsVisible() ? ftxui::window(	//rocket
				ftxui::text("ROCKET") | ftxui::bold,
				ftxui::vbox({
					ftxui::text("To the moon (one way trip)"),
					ftxui::hbox({
						ftxui::text("Cost: " + std::format(std::locale("en-US"),"{:.0Lf}", rocketCost)),
					buyRocket.Render(),
					})
				}) 
			) | ftxui::color(ftxui::Color::Blue) : ftxui::emptyElement(),
			}) | ftxui::border;
		});

	ftxui::Loop loop(&screen, renderer); //update screen

	while (running == 1) { //MAIN GAME LOOP

		curdsPerSecond = gen1.getCPS() + gen2.getCPS() + gen3.getCPS() + gen4.getCPS() + gen5.getCPS() + gen6.getCPS();
		
		now = std::chrono::steady_clock::now(); //init moved up (used for accum)
		elapsedSeconds = std::chrono::duration<double>(now - lastTime).count();
		lastTime = now;
		
		curdAccum.Call(now, currentCurds, curdsPerSecond, producedCurds);

		currentCurds = currentCurds + (curdsPerSecond * elapsedSeconds);
		producedCurds = producedCurds + (curdsPerSecond * elapsedSeconds);

		screen.PostEvent(ftxui::Event::Custom); //dummy event. force screen redraw every loop, for autonomous updates
		loop.RunOnce(); //non-blocking. pass manual event to renderer, screen redraw for click-driven updates

		std::this_thread::sleep_for(std::chrono::milliseconds(16));	//60 "fps"
	}
}

